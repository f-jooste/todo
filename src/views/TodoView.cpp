#include "TodoView.h"

#include <iostream>
#include <termios.h>
#include <unistd.h>

namespace {
struct termios originalTermios;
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
