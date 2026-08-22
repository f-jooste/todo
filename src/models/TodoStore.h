#pragma once

#include <string>
#include <vector>

#include "Todo.h"

std::vector<Todo> loadTodos(const std::string& filePath);
void saveTodos(const std::string& filePath, const std::vector<Todo>& todos);
