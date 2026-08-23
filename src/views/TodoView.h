#pragma once

#include <vector>

#include "../models/Todo.h"

void displayTodos(const std::vector<Todo>& todos, int selectedIndex = -1);
void showHelp();
void enterFullScreenMode();
void exitFullScreenMode();
void enableRawMode();
void disableRawMode();
void clearScreen();
