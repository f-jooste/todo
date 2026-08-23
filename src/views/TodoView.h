#pragma once

#include <vector>

#include "../models/Todo.h"

void displayTodos(const std::vector<Todo>& todos, int selectedIndex = -1);
void displayTodoDetail(const std::vector<Todo>& todos, int selectedIndex, const Todo& detail);
void redrawDetailField(bool isTitleField, const std::string& text, int cursorPos);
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
