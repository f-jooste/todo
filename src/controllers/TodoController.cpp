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

}  // namespace

void runTodoApp(const std::string& filePath) {
    std::vector<Todo> todos = loadTodos(filePath);
    int selectedIndex = 0;

    while (true) {
        clearScreen();
        displayTodos(todos, todos.empty() ? -1 : selectedIndex);
        std::cout << "\nj/k move  o add  q quit" << std::endl;

        char key = 0;
        if (!std::cin.get(key) || key == 'q') {
            break;
        }

        if (key == 'j' && !todos.empty()) {
            selectedIndex = std::min(selectedIndex + 1, static_cast<int>(todos.size()) - 1);
        } else if (key == 'k' && !todos.empty()) {
            selectedIndex = std::max(selectedIndex - 1, 0);
        } else if (key == 'o') {
            disableRawMode();
            todos.push_back(promptForNewTodo(nextId(todos)));
            saveTodos(filePath, todos);
            selectedIndex = static_cast<int>(todos.size()) - 1;
            enableRawMode();
        }
    }
}
