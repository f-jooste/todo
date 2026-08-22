#include "TodoController.h"

#include <algorithm>
#include <iostream>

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

Todo promptForEditedTodo(const Todo& existing) {
    Todo todo = existing;

    std::cout << "Title [" << existing.title << "]: ";
    std::string title;
    std::getline(std::cin, title);
    if (!title.empty()) {
        todo.title = title;
    }

    std::cout << "Notes [" << existing.notes << "]: ";
    std::string notes;
    std::getline(std::cin, notes);
    if (!notes.empty()) {
        todo.notes = notes;
    }

    return todo;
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

void recordUndoPoint(std::vector<std::vector<Todo>>& undoStack,
                      std::vector<std::vector<Todo>>& redoStack,
                      const std::vector<Todo>& todos) {
    undoStack.push_back(todos);
    redoStack.clear();
}

}  // namespace

void runTodoApp(const std::string& filePath) {
    std::vector<Todo> todos = loadTodos(filePath);
    int selectedIndex = 0;
    std::vector<std::vector<Todo>> undoStack;
    std::vector<std::vector<Todo>> redoStack;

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
        displayTodos(visibleTodos, visibleTodos.empty() ? -1 : selectedIndex);
        std::cout << "\nj/k move  gg top  G bottom  o/O add  i/a edit  d done  u undo  ^R redo  q quit"
                   << std::endl;

        char key = 0;
        if (!std::cin.get(key) || key == 'q') {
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
            recordUndoPoint(undoStack, redoStack, todos);
            todos[visible[selectedIndex]].done = true;
            saveTodos(filePath, todos);
        } else if ((key == 'i' || key == 'a') && !visible.empty()) {
            recordUndoPoint(undoStack, redoStack, todos);

            disableRawMode();
            todos[visible[selectedIndex]] = promptForEditedTodo(todos[visible[selectedIndex]]);
            saveTodos(filePath, todos);
            enableRawMode();
        } else if (key == 'u') {
            if (!undoStack.empty()) {
                redoStack.push_back(todos);
                todos = undoStack.back();
                undoStack.pop_back();
                saveTodos(filePath, todos);
            }
        } else if (key == 18) {  // Ctrl-R
            if (!redoStack.empty()) {
                undoStack.push_back(todos);
                todos = redoStack.back();
                redoStack.pop_back();
                saveTodos(filePath, todos);
            }
        } else if (key == 'o' || key == 'O') {
            int insertPos;
            if (visible.empty()) {
                insertPos = static_cast<int>(todos.size());
            } else if (key == 'o') {
                insertPos = visible[selectedIndex] + 1;
            } else {
                insertPos = visible[selectedIndex];
            }

            recordUndoPoint(undoStack, redoStack, todos);

            disableRawMode();
            Todo todo = promptForNewTodo(nextId(todos));
            todos.insert(todos.begin() + insertPos, todo);
            saveTodos(filePath, todos);
            enableRawMode();

            std::vector<int> updatedVisible = visibleIndices(todos);
            auto it = std::find(updatedVisible.begin(), updatedVisible.end(), insertPos);
            selectedIndex = (it != updatedVisible.end())
                ? static_cast<int>(it - updatedVisible.begin())
                : static_cast<int>(updatedVisible.size()) - 1;
        }
    }
}
