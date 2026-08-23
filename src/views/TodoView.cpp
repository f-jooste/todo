#include "TodoView.h"

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <termios.h>
#include <unistd.h>

namespace {
struct termios originalTermios;

// Classic man(7) macros so `man -l` renders this like any other manual page.
const char* kHelpSource = R"(.TH TODO 1 "" "" "Todo Manual"
.SH NAME
todo \- terminal todo list manager
.SH DESCRIPTION
todo is a full-screen terminal todo list manager navigated with vim-style
key bindings. Tasks are stored as JSON and saved automatically after every
change.
.SH NAVIGATION
.TP
.B j / k
Move the selection down / up.
.TP
.B gg
Jump to the first task.
.TP
.B G
Jump to the last task.
.SH EDITING
.TP
.B o / O
Insert a new task below / above the selected task.
.TP
.B i / a
Edit the selected task.
.TP
.B d
Mark the selected task as done.
.SH HISTORY
.TP
.B u
Undo the last change.
.TP
.B Ctrl-R
Redo the last undone change.
.SH COMMANDS
.TP
.B :help
Open this manual page.
.SH QUITTING
.TP
.B q
Save and exit, returning to the shell.
)";
}  // namespace

void displayTodos(const std::vector<Todo>& todos, int selectedIndex) {
    if (todos.empty()) {
        std::cout << "No todos yet. Add one to get started!" << std::endl;
        return;
    }

    for (size_t i = 0; i < todos.size(); ++i) {
        const Todo& todo = todos[i];
        std::cout << (static_cast<int>(i) == selectedIndex ? "> " : "  ");
        std::cout << "[" << todo.id << "] " << todo.title;
        if (!todo.notes.empty()) {
            std::cout << " - " << todo.notes;
        }
        std::cout << std::endl;
    }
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
}

void disableRawMode() {
    tcsetattr(STDIN_FILENO, TCSAFLUSH, &originalTermios);
}

void clearScreen() {
    std::cout << "\033[2J\033[H";
}
