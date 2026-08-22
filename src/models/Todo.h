#pragma once

#include <string>

struct Todo {
    int id;
    std::string title;
    std::string notes;
    bool done = false;
};
