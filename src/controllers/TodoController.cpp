#include "TodoController.h"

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
    displayTodos(todos);

    while (true) {
        std::cout << "\n[a]dd a todo, [q]uit: ";
        std::string choice;
        if (!std::getline(std::cin, choice) || choice == "q" || choice == "Q") {
            break;
        }

        if (choice == "a" || choice == "A") {
            todos.push_back(promptForNewTodo(nextId(todos)));
            saveTodos(filePath, todos);
            displayTodos(todos);
        }
    }
}
