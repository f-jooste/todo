#pragma once

#include <vector>

#include "../models/Todo.h"

void displayTodos(const std::vector<Todo>& todos, int selectedIndex = -1);
void displayTodoDetail(const std::vector<Todo>& todos, int selectedIndex, const Todo& detail);
void displayHelpHint();
void beginPrompt(const std::string& label);
void showHelp();
void enterFullScreenMode();
void exitFullScreenMode();
void enableRawMode();
void disableRawMode();
void clearScreen();
void installResizeHandler();
bool terminalResizePending();
