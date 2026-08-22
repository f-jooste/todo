#pragma once

#include <string>
#include <vector>

#include "Todo.h"

std::vector<Todo> loadTodos(const std::string& filePath);
