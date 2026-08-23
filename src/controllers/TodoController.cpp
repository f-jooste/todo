#include "TodoController.h"

#include <algorithm>
#include <cerrno>
#include <cstdlib>
#include <functional>
#include <iostream>
#include <optional>
#include <poll.h>
#include <unistd.h>
#include <vector>

#include "../models/Todo.h"
#include "../models/TodoStore.h"
#include "../views/TodoView.h"

namespace {

enum class KeyReadResult { Key, Resized, Eof };

// Reads a single byte from stdin, retrying across signal interruptions unless
// the interruption was a terminal resize, in which case the caller is told so
// it can redraw before waiting for the next key.
KeyReadResult readKeyInterruptible(char& outKey) {
    while (true) {
        ssize_t n = read(STDIN_FILENO, &outKey, 1);
        if (n == 1) {
            return KeyReadResult::Key;
        }
        if (n < 0 && errno == EINTR) {
            if (terminalResizePending()) {
                return KeyReadResult::Resized;
            }
            continue;
        }
        return KeyReadResult::Eof;
    }
}

// Peeks at stdin for up to timeoutMs, used to tell a lone Escape apart from the
// start of a multi-byte arrow/Home/End/Delete escape sequence. A timeout or an
// EINTR (e.g. from a resize) is reported as "nothing arrived" without touching
// the resize flag, so a real resize is simply picked up on the next full key read.
bool tryReadWithTimeout(char& outC, int timeoutMs) {
    struct pollfd pfd {STDIN_FILENO, POLLIN, 0};
    int ret = poll(&pfd, 1, timeoutMs);
    if (ret <= 0) {
        return false;
    }
    return read(STDIN_FILENO, &outC, 1) == 1;
}

enum class EditKey { Char, Left, Right, Home, End, Backspace, Delete, Enter, ShiftEnter, Escape, Resized, Eof, Ignore };

struct EditKeyEvent {
    EditKey type;
    char ch = 0;
};

// Splits a CSI sequence's numeric parameter block ("1;5", "27;2;13") on ';'.
std::vector<std::string> splitCsiParams(const std::string& params) {
    std::vector<std::string> parts;
    std::string current;
    for (char c : params) {
        if (c == ';') {
            parts.push_back(current);
            current.clear();
        } else {
            current += c;
        }
    }
    parts.push_back(current);
    return parts;
}

// A CSI modifier parameter encodes the pressed modifiers as (1 + bitmask),
// with the Shift bit as the lowest bit, so a plain Shift is "2".
bool hasShiftModifier(const std::string& modifierParam) {
    if (modifierParam.empty()) {
        return false;
    }
    int mod = std::atoi(modifierParam.c_str());
    return ((mod - 1) & 1) != 0;
}

// Reads one logical key for the in-pane field editor, decoding ANSI CSI escape
// sequences (arrows, Home/End, Delete, and Shift+Enter as reported by
// terminals that support Kitty's keyboard protocol or xterm's
// modifyOtherKeys) in addition to plain characters.
EditKeyEvent readEditKey() {
    char c = 0;
    KeyReadResult result = readKeyInterruptible(c);
    if (result == KeyReadResult::Eof) {
        return {EditKey::Eof};
    }
    if (result == KeyReadResult::Resized) {
        return {EditKey::Resized};
    }

    if (c == 27) {  // Escape, or the start of a CSI sequence
        char c2 = 0;
        if (!tryReadWithTimeout(c2, 50) || c2 != '[') {
            return {EditKey::Escape};
        }
        std::string params;
        char cn = 0;
        if (!tryReadWithTimeout(cn, 50)) {
            return {EditKey::Escape};
        }
        while ((cn >= '0' && cn <= '9') || cn == ';') {
            params += cn;
            if (!tryReadWithTimeout(cn, 50)) {
                return {EditKey::Ignore};
            }
        }
        char finalByte = cn;

        if (finalByte == 'C') return {EditKey::Right};
        if (finalByte == 'D') return {EditKey::Left};
        if (finalByte == 'H') return {EditKey::Home};
        if (finalByte == 'F') return {EditKey::End};

        if (finalByte == '~') {
            std::vector<std::string> parts = splitCsiParams(params);
            if (parts[0] == "1") return {EditKey::Home};
            if (parts[0] == "3") return {EditKey::Delete};
            if (parts[0] == "4") return {EditKey::End};
            // xterm modifyOtherKeys reports Enter as "27;<modifier>;13~".
            if (parts[0] == "27" && parts.size() >= 3 && parts[2] == "13") {
                return hasShiftModifier(parts[1]) ? EditKeyEvent{EditKey::ShiftEnter}
                                                   : EditKeyEvent{EditKey::Enter};
            }
            return {EditKey::Ignore};
        }

        if (finalByte == 'u') {
            // Kitty keyboard protocol reports Enter as "13;<modifier>u".
            std::vector<std::string> parts = splitCsiParams(params);
            if (parts[0] == "13") {
                bool shift = parts.size() >= 2 && hasShiftModifier(parts[1]);
                return shift ? EditKeyEvent{EditKey::ShiftEnter} : EditKeyEvent{EditKey::Enter};
            }
            return {EditKey::Ignore};
        }

        return {EditKey::Ignore};
    }
    if (c == '\n' || c == '\r') {
        return {EditKey::Enter};
    }
    if (c == 127 || c == 8) {
        return {EditKey::Backspace};
    }
    return {EditKey::Char, c};
}

// Edits text in place in the detail pane's title/notes field, with a real cursor
// that Left/Right/Home/End move and Backspace/Delete edit at. Returns the text
// exactly as shown when Enter is pressed, or nullopt if cancelled (Escape/EOF).
std::optional<std::string> readFieldWithCursor(bool isTitleField, const std::string& initialValue,
                                                const std::function<void()>& renderBackground) {
    std::string input = initialValue;
    int cursorPos = static_cast<int>(input.size());
    redrawDetailField(isTitleField, input, cursorPos);

    while (true) {
        EditKeyEvent event = readEditKey();
        switch (event.type) {
            case EditKey::Eof:
            case EditKey::Escape:
                return std::nullopt;
            case EditKey::Enter:
                return input;
            case EditKey::ShiftEnter:
                // Titles are single-line; only the notes field accepts a
                // literal newline, so a normal editor's Shift+Enter works.
                if (!isTitleField) {
                    input.insert(static_cast<size_t>(cursorPos), 1, '\n');
                    ++cursorPos;
                    redrawDetailField(isTitleField, input, cursorPos);
                }
                break;
            case EditKey::Resized:
                renderBackground();
                redrawDetailField(isTitleField, input, cursorPos);
                break;
            case EditKey::Left:
                if (cursorPos > 0) {
                    --cursorPos;
                }
                redrawDetailField(isTitleField, input, cursorPos);
                break;
            case EditKey::Right:
                if (cursorPos < static_cast<int>(input.size())) {
                    ++cursorPos;
                }
                redrawDetailField(isTitleField, input, cursorPos);
                break;
            case EditKey::Home:
                cursorPos = 0;
                redrawDetailField(isTitleField, input, cursorPos);
                break;
            case EditKey::End:
                cursorPos = static_cast<int>(input.size());
                redrawDetailField(isTitleField, input, cursorPos);
                break;
            case EditKey::Backspace:
                if (cursorPos > 0) {
                    input.erase(cursorPos - 1, 1);
                    --cursorPos;
                    redrawDetailField(isTitleField, input, cursorPos);
                }
                break;
            case EditKey::Delete:
                if (cursorPos < static_cast<int>(input.size())) {
                    input.erase(cursorPos, 1);
                    redrawDetailField(isTitleField, input, cursorPos);
                }
                break;
            case EditKey::Char:
                input.insert(static_cast<size_t>(cursorPos), 1, event.ch);
                ++cursorPos;
                redrawDetailField(isTitleField, input, cursorPos);
                break;
            case EditKey::Ignore:
                break;
        }
    }
}

int nextId(const std::vector<Todo>& todos) {
    int maxId = 0;
    for (const Todo& todo : todos) {
        if (todo.id > maxId) {
            maxId = todo.id;
        }
    }
    return maxId + 1;
}

// Creates a new todo by editing directly in the detail pane: title first (Enter
// advances to notes; an empty title cancels), then notes (Enter saves). Escape at
// either step abandons the whole thing, discarding any title already typed.
std::optional<Todo> promptForNewTodoInPane(int id, const std::vector<Todo>& visibleTodos, int selectedIndex) {
    Todo newTodo;
    newTodo.id = id;

    auto renderNewTodoBackground = [&]() {
        clearScreen();
        displayTodoDetail(visibleTodos, selectedIndex, newTodo);
        displayHelpHint();
    };
    renderNewTodoBackground();

    std::optional<std::string> title = readFieldWithCursor(true, "", renderNewTodoBackground);
    if (!title || title->empty()) {
        return std::nullopt;
    }
    newTodo.title = *title;
    renderNewTodoBackground();

    std::optional<std::string> notes = readFieldWithCursor(false, "", renderNewTodoBackground);
    if (!notes) {
        return std::nullopt;
    }
    newTodo.notes = *notes;

    return newTodo;
}

// Reads a line character-by-character in raw mode at the bottom-row prompt
// so Escape can abort it cleanly, as if it had never been started. Used for
// both ':' commands and single-field todo edits. On a terminal resize,
// renderBackground redraws the list/detail pane before the prompt and its
// in-progress input are reprinted on the (possibly relocated) bottom row.
std::optional<std::string> readRawLine(const std::string& label,
                                        const std::function<void()>& renderBackground) {
    std::string input;
    beginPrompt(label);

    while (true) {
        char c = 0;
        KeyReadResult result = readKeyInterruptible(c);
        if (result == KeyReadResult::Eof) {
            return std::nullopt;
        }
        if (result == KeyReadResult::Resized) {
            renderBackground();
            beginPrompt(label);
            std::cout << input << std::flush;
            continue;
        }

        if (c == 27) {  // Escape
            return std::nullopt;
        } else if (c == '\n' || c == '\r') {
            return input;
        } else if (c == 127 || c == 8) {  // Backspace
            if (!input.empty()) {
                input.pop_back();
                std::cout << "\b \b" << std::flush;
            }
        } else {
            input += c;
            std::cout << c << std::flush;
        }
    }
}

std::vector<int> visibleIndices(const std::vector<Todo>& todos) {
    std::vector<int> indices;
    for (int i = 0; i < static_cast<int>(todos.size()); ++i) {
        if (!todos[i].done) {
            indices.push_back(i);
        }
    }
    return indices;
}

void recordUndoPoint(const std::string& historyFilePath,
                      std::vector<std::vector<Todo>>& undoStack,
                      std::vector<std::vector<Todo>>& redoStack,
                      const std::vector<Todo>& todos) {
    undoStack.push_back(todos);
    redoStack.clear();
    saveHistory(historyFilePath, {undoStack, redoStack});
}

}  // namespace

void runTodoApp(const std::string& todosFilePath, const std::string& historyFilePath) {
    std::vector<Todo> todos = loadTodos(todosFilePath);
    int selectedIndex = 0;
    bool detailOpen = false;
    TodoHistory history = loadHistory(historyFilePath);
    std::vector<std::vector<Todo>> undoStack = history.undoStack;
    std::vector<std::vector<Todo>> redoStack = history.redoStack;

    while (true) {
        std::vector<int> visible = visibleIndices(todos);
        if (selectedIndex >= static_cast<int>(visible.size())) {
            selectedIndex = static_cast<int>(visible.size()) - 1;
        }
        if (selectedIndex < 0) {
            selectedIndex = 0;
        }

        std::vector<Todo> visibleTodos;
        for (int idx : visible) {
            visibleTodos.push_back(todos[idx]);
        }

        if (detailOpen && visible.empty()) {
            detailOpen = false;
        }
        auto renderBackground = [&]() {
            clearScreen();
            if (detailOpen && !visible.empty()) {
                displayTodoDetail(visibleTodos, selectedIndex, todos[visible[selectedIndex]]);
            } else {
                displayTodos(visibleTodos, visibleTodos.empty() ? -1 : selectedIndex);
            }
            displayHelpHint();
        };
        renderBackground();

        char key = 0;
        KeyReadResult keyResult = readKeyInterruptible(key);
        if (keyResult == KeyReadResult::Resized) {
            continue;
        }
        if (keyResult == KeyReadResult::Eof) {
            break;
        }
        if (key == 'q') {
            if (detailOpen) {
                detailOpen = false;
                continue;
            }
            break;
        }

        if (key == 'j' && !visible.empty()) {
            selectedIndex = std::min(selectedIndex + 1, static_cast<int>(visible.size()) - 1);
        } else if (key == 'k' && !visible.empty()) {
            selectedIndex = std::max(selectedIndex - 1, 0);
        } else if (key == 'G' && !visible.empty()) {
            selectedIndex = static_cast<int>(visible.size()) - 1;
        } else if (key == 'g') {
            char nextKey = 0;
            if (readKeyInterruptible(nextKey) == KeyReadResult::Key && nextKey == 'g' && !visible.empty()) {
                selectedIndex = 0;
            }
        } else if (key == 'd' && !visible.empty()) {
            recordUndoPoint(historyFilePath, undoStack, redoStack, todos);
            todos[visible[selectedIndex]].done = true;
            saveTodos(todosFilePath, todos);
            detailOpen = false;
        } else if (key == 'i' && !visible.empty()) {
            Todo& todo = todos[visible[selectedIndex]];
            if (!detailOpen) {
                detailOpen = true;
                renderBackground();
            }
            std::optional<std::string> title = readFieldWithCursor(true, todo.title, renderBackground);
            if (title) {
                recordUndoPoint(historyFilePath, undoStack, redoStack, todos);
                todo.title = *title;
                saveTodos(todosFilePath, todos);
            }
        } else if (key == 'a' && !visible.empty()) {
            Todo& todo = todos[visible[selectedIndex]];
            if (!detailOpen) {
                detailOpen = true;
                renderBackground();
            }
            std::optional<std::string> notes = readFieldWithCursor(false, todo.notes, renderBackground);
            if (notes) {
                recordUndoPoint(historyFilePath, undoStack, redoStack, todos);
                todo.notes = *notes;
                saveTodos(todosFilePath, todos);
            }
        } else if (key == 'u') {
            if (!undoStack.empty()) {
                redoStack.push_back(todos);
                todos = undoStack.back();
                undoStack.pop_back();
                saveTodos(todosFilePath, todos);
                saveHistory(historyFilePath, {undoStack, redoStack});
            }
        } else if (key == 18) {  // Ctrl-R
            if (!redoStack.empty()) {
                undoStack.push_back(todos);
                todos = redoStack.back();
                redoStack.pop_back();
                saveTodos(todosFilePath, todos);
                saveHistory(historyFilePath, {undoStack, redoStack});
            }
        } else if (key == ':') {
            std::optional<std::string> command = readRawLine(":", renderBackground);
            if (command && (*command == "help" || *command == "h")) {
                disableRawMode();
                showHelp();
                enableRawMode();
            }
        } else if ((key == '\n' || key == '\r') && !visible.empty()) {
            detailOpen = true;
        } else if ((key == 'o' || key == 'O') && !detailOpen) {
            int insertPos;
            if (visible.empty()) {
                insertPos = static_cast<int>(todos.size());
            } else if (key == 'o') {
                insertPos = visible[selectedIndex] + 1;
            } else {
                insertPos = visible[selectedIndex];
            }

            std::optional<Todo> newTodo = promptForNewTodoInPane(nextId(todos), visibleTodos, selectedIndex);
            if (newTodo) {
                recordUndoPoint(historyFilePath, undoStack, redoStack, todos);
                todos.insert(todos.begin() + insertPos, *newTodo);
                saveTodos(todosFilePath, todos);

                std::vector<int> updatedVisible = visibleIndices(todos);
                auto it = std::find(updatedVisible.begin(), updatedVisible.end(), insertPos);
                selectedIndex = (it != updatedVisible.end())
                    ? static_cast<int>(it - updatedVisible.begin())
                    : static_cast<int>(updatedVisible.size()) - 1;
            }
        }
    }
}
