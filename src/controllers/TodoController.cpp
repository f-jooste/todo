#include "TodoController.h"

#include <algorithm>
#include <iostream>
#include <optional>

#include "../models/Todo.h"
#include "../models/TodoStore.h"
#include "../views/TodoView.h"

namespace {

int nextId(const std::vector<Todo>& todos) {
    int maxId = 0;
    for (const Todo& todo : todos) {
        if (todo.id > maxId) {
            maxId = todo.id;
        }
    }
    return maxId + 1;
}

Todo promptForNewTodo(int id) {
    Todo todo;
    todo.id = id;

    std::cout << "Title: ";
    std::getline(std::cin, todo.title);

    std::cout << "Notes: ";
    std::getline(std::cin, todo.notes);

    return todo;
}

// Reads a line character-by-character in raw mode at the bottom-row prompt
// so Escape can abort it cleanly, as if it had never been started. Used for
// both ':' commands and single-field todo edits.
std::optional<std::string> readRawLine(const std::string& label) {
    std::string input;
    beginPrompt(label);

    while (true) {
        char c = 0;
        if (!std::cin.get(c)) {
            return std::nullopt;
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

        clearScreen();
        if (detailOpen && !visible.empty()) {
            displayTodoDetail(visibleTodos, selectedIndex, todos[visible[selectedIndex]]);
        } else {
            detailOpen = false;
            displayTodos(visibleTodos, visibleTodos.empty() ? -1 : selectedIndex);
        }
        displayHelpHint();

        char key = 0;
        if (!std::cin.get(key)) {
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
            if (std::cin.get(nextKey) && nextKey == 'g' && !visible.empty()) {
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
                displayTodoDetail(visibleTodos, selectedIndex, todo);
            }
            std::optional<std::string> title = readRawLine("Title [" + todo.title + "]: ");
            if (title) {
                recordUndoPoint(historyFilePath, undoStack, redoStack, todos);
                if (!title->empty()) {
                    todo.title = *title;
                }
                saveTodos(todosFilePath, todos);
            }
        } else if (key == 'a' && !visible.empty()) {
            Todo& todo = todos[visible[selectedIndex]];
            if (!detailOpen) {
                detailOpen = true;
                displayTodoDetail(visibleTodos, selectedIndex, todo);
            }
            std::optional<std::string> notes = readRawLine("Notes [" + todo.notes + "]: ");
            if (notes) {
                recordUndoPoint(historyFilePath, undoStack, redoStack, todos);
                if (!notes->empty()) {
                    todo.notes = *notes;
                }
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
            std::optional<std::string> command = readRawLine(":");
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

            recordUndoPoint(historyFilePath, undoStack, redoStack, todos);

            disableRawMode();
            Todo todo = promptForNewTodo(nextId(todos));
            todos.insert(todos.begin() + insertPos, todo);
            saveTodos(todosFilePath, todos);
            enableRawMode();

            std::vector<int> updatedVisible = visibleIndices(todos);
            auto it = std::find(updatedVisible.begin(), updatedVisible.end(), insertPos);
            selectedIndex = (it != updatedVisible.end())
                ? static_cast<int>(it - updatedVisible.begin())
                : static_cast<int>(updatedVisible.size()) - 1;
        }
    }
}
