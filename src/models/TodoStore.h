#pragma once

#include <string>
#include <vector>

#include "Todo.h"

std::vector<Todo> loadTodos(const std::string& filePath);
void saveTodos(const std::string& filePath, const std::vector<Todo>& todos);

struct TodoHistory {
    std::vector<std::vector<Todo>> undoStack;
    std::vector<std::vector<Todo>> redoStack;
};

TodoHistory loadHistory(const std::string& filePath);
void saveHistory(const std::string& filePath, const TodoHistory& history);
