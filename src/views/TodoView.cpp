#include "TodoView.h"

#include <iostream>

void displayTodos(const std::vector<Todo>& todos) {
    if (todos.empty()) {
        std::cout << "No todos yet. Add one to get started!" << std::endl;
        return;
    }

    for (const Todo& todo : todos) {
        std::cout << "[" << todo.id << "] " << todo.title;
        if (!todo.notes.empty()) {
            std::cout << " - " << todo.notes;
        }
        std::cout << std::endl;
    }
}

void enterFullScreenMode() {
    std::cout << "\033[?1049h\033[2J\033[H";
}

void exitFullScreenMode() {
    std::cout << "\033[?1049l";
}
