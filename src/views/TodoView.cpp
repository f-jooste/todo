#include "TodoView.h"

#include <csignal>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sys/ioctl.h>
#include <termios.h>
#include <unistd.h>

namespace {
struct termios originalTermios;
volatile std::sig_atomic_t g_resizePending = 0;

void handleResizeSignal(int) {
    g_resizePending = 1;
}

void getTerminalSize(int& rows, int& cols) {
    struct winsize ws;
    if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &ws) == 0 && ws.ws_row > 0 && ws.ws_col > 0) {
        rows = ws.ws_row;
        cols = ws.ws_col;
    } else {
        rows = 24;
        cols = 80;
    }
}

struct DetailLayout {
    int rows;
    int cols;
    int leftWidth;
    int dividerCol;
    int rightCol;
};

// Matches displayTodoDetail's rightLines ordering: title, blank, "Notes:", notes.
constexpr int kTitleFieldRow = 1;
constexpr int kNotesFieldRow = 4;

std::vector<std::string> splitLines(const std::string& text) {
    std::vector<std::string> lines;
    std::string current;
    for (char c : text) {
        if (c == '\n') {
            lines.push_back(current);
            current.clear();
        } else {
            current += c;
        }
    }
    lines.push_back(current);
    return lines;
}

DetailLayout computeDetailLayout() {
    DetailLayout layout;
    getTerminalSize(layout.rows, layout.cols);

    layout.leftWidth = layout.cols * 35 / 100;
    if (layout.leftWidth < 10) {
        layout.leftWidth = 10;
    }
    layout.dividerCol = layout.leftWidth + 1;
    layout.rightCol = layout.leftWidth + 3;
    return layout;
}

// Classic man(7) macros so `man -l` renders this like any other manual page.
const char* kHelpSource = R"(.TH TODO 1 "" "" "Todo Manual"
.SH NAME
todo \- terminal todo list manager
.SH DESCRIPTION
todo is a full-screen terminal todo list manager navigated with vim-style
key bindings. Tasks are stored as JSON and saved automatically after every
change. It has two views: the list, and a detail pane for a single task.
.SH NAVIGATION
.TP
.B j / k
Move the selection down / up. Works in the list and in the detail pane; in
the pane, the newly selected task's details replace what's shown.
.TP
.B gg
Jump to the first task.
.TP
.B G
Jump to the last task.
.SH DETAIL PANE
.TP
.B Enter
Open a detail pane for the selected task, showing its title and notes.
.TP
.B q
Close the detail pane and return to the list. Quits the app instead when no
pane is open.
.SH EDITING
.TP
.B i
Edit the selected task's title in place, with a cursor in the detail pane.
Opens the detail pane first if it isn't already open. Left/Right move the
cursor, Home/End jump to the start/end, Backspace/Delete remove characters
at the cursor, and Enter saves exactly what's shown. Press Escape to cancel
without making any change.
.TP
.B a
Edit the selected task's notes in place, the same way as
.BR i ,
except Shift+Enter inserts a newline instead of saving, so notes can span
multiple lines.
Opens the detail pane first if it isn't already open. Press Escape to
cancel without making any change.
.TP
.B o / O
Insert a new task below / above the selected task. List view only. Opens the
detail pane with the cursor in the title field; Enter moves to notes, and
Enter again saves the new task. Escape, or pressing Enter on an empty
title, cancels without creating anything.
.TP
.B d
Mark the selected task as done. Closes the detail pane automatically if it
was open, since the task disappears from the list.
.SH HISTORY
.TP
.B u
Undo the last change. Works in the list and in the detail pane.
.TP
.B Ctrl-R
Redo the last undone change. Works in the list and in the detail pane.
.SH COMMANDS
.TP
.B :help
Open this manual page. Works from the list or the detail pane. Press
Escape while typing a command to cancel it.
.SH QUITTING
.TP
.B q
From the list view: save and exit, returning to the shell.
)";
}  // namespace

void displayTodos(const std::vector<Todo>& todos, int selectedIndex) {
    if (todos.empty()) {
        std::cout << "No todos yet. Add one to get started!" << std::endl;
        return;
    }

    for (size_t i = 0; i < todos.size(); ++i) {
        const Todo& todo = todos[i];
        std::cout << (static_cast<int>(i) == selectedIndex ? "> " : "  ") << todo.title << std::endl;
    }
}

void displayHelpHint() {
    int rows = 0;
    int cols = 0;
    getTerminalSize(rows, cols);

    std::cout << "\033[" << rows << ";1H"
               << "\033[3m\033[2mtype :help to see list of commands\033[0m" << std::flush;
}

void beginPrompt(const std::string& label) {
    int rows = 0;
    int cols = 0;
    getTerminalSize(rows, cols);

    std::cout << "\033[" << rows << ";1H\033[2K" << label << std::flush;
}

void displayTodoDetail(const std::vector<Todo>& todos, int selectedIndex, const Todo& detail) {
    DetailLayout layout = computeDetailLayout();
    int rows = layout.rows;
    int leftWidth = layout.leftWidth;
    int dividerCol = layout.dividerCol;
    int rightCol = layout.rightCol;

    std::vector<std::string> leftLines;
    for (size_t i = 0; i < todos.size(); ++i) {
        std::string line = (static_cast<int>(i) == selectedIndex ? "> " : "  ") + todos[i].title;
        if (static_cast<int>(line.size()) > leftWidth - 1) {
            line = line.substr(0, leftWidth - 1);
        }
        leftLines.push_back(line);
    }

    std::vector<std::string> rightLines;
    rightLines.push_back("\033[1m\033[4m" + detail.title + "\033[0m");
    rightLines.push_back("");
    rightLines.push_back("Notes:");
    if (detail.notes.empty()) {
        rightLines.push_back("(none)");
    } else {
        for (const std::string& line : splitLines(detail.notes)) {
            rightLines.push_back(line);
        }
    }

    int contentRows = rows - 1;  // leave the last row for the help hint
    for (int row = 0; row < contentRows; ++row) {
        std::string left = (row < static_cast<int>(leftLines.size())) ? leftLines[row] : "";
        std::cout << "\033[" << (row + 1) << ";1H" << left;
        std::cout << "\033[" << (row + 1) << ";" << dividerCol << "H|";

        if (row < static_cast<int>(rightLines.size())) {
            std::cout << "\033[" << (row + 1) << ";" << rightCol << "H" << rightLines[row];
        }
    }
    std::cout << std::flush;
}

// Redraws a detail-pane field and positions the cursor. The title field is
// always a single line; the notes field can span multiple lines (inserted
// via Shift+Enter), so every row it could occupy is repainted each call to
// clear out lines left behind when the text gets shorter.
void redrawDetailField(bool isTitleField, const std::string& text, int cursorPos) {
    DetailLayout layout = computeDetailLayout();
    int startRow = isTitleField ? kTitleFieldRow : kNotesFieldRow;
    int lastRow = isTitleField ? kTitleFieldRow : (layout.rows - 1);

    std::vector<std::string> lines = splitLines(text);
    for (int row = startRow; row <= lastRow; ++row) {
        size_t idx = static_cast<size_t>(row - startRow);
        std::string lineText = idx < lines.size() ? lines[idx] : "";
        std::cout << "\033[" << row << ";" << layout.rightCol << "H\033[K" << lineText;
    }

    int cursorRow = startRow;
    int cursorCol = layout.rightCol;
    int remaining = cursorPos;
    for (size_t i = 0; i < lines.size(); ++i) {
        int lineLen = static_cast<int>(lines[i].size());
        if (remaining <= lineLen) {
            cursorRow = startRow + static_cast<int>(i);
            cursorCol = layout.rightCol + remaining;
            break;
        }
        remaining -= lineLen + 1;  // +1 for the newline separator
    }

    std::cout << "\033[" << cursorRow << ";" << cursorCol << "H" << std::flush;
}

void showHelp() {
    std::filesystem::path helpPath =
        std::filesystem::temp_directory_path() / ("todo-help." + std::to_string(getpid()) + ".1");

    std::ofstream file(helpPath);
    file << kHelpSource;
    file.close();

    exitFullScreenMode();
    std::string command = "MANPAGER=less man -l \"" + helpPath.string() + "\"";
    if (std::system(command.c_str()) != 0) {
        std::system(("less \"" + helpPath.string() + "\"").c_str());
    }
    enterFullScreenMode();

    std::filesystem::remove(helpPath);
}

void enterFullScreenMode() {
    std::cout << "\033[?1049h\033[2J\033[H";
}

void exitFullScreenMode() {
    std::cout << "\033[?1049l";
}

void enableRawMode() {
    tcgetattr(STDIN_FILENO, &originalTermios);
    struct termios raw = originalTermios;
    raw.c_lflag &= ~(ECHO | ICANON);
    tcsetattr(STDIN_FILENO, TCSAFLUSH, &raw);

    // Ask the terminal to report Shift with Enter (and other keys) as a
    // distinct escape sequence instead of the plain \r every terminal sends
    // by default. Kitty's protocol (query-able, so harmless if unsupported)
    // and xterm's modifyOtherKeys are both requested since support is split
    // across terminal emulators; unsupported terminals just ignore these.
    std::cout << "\033[>1u" << "\033[>4;2m" << std::flush;
}

void disableRawMode() {
    std::cout << "\033[<u" << "\033[>4;0m" << std::flush;
    tcsetattr(STDIN_FILENO, TCSAFLUSH, &originalTermios);
}

void clearScreen() {
    std::cout << "\033[2J\033[H";
}

void installResizeHandler() {
    struct sigaction sa {};
    sa.sa_handler = handleResizeSignal;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = 0;  // no SA_RESTART, so blocking reads get interrupted
    sigaction(SIGWINCH, &sa, nullptr);
}

bool terminalResizePending() {
    if (g_resizePending) {
        g_resizePending = 0;
        return true;
    }
    return false;
}
