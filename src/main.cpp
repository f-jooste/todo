#include "models/TodoStore.h"
#include "views/TodoView.h"

int main() {
    auto todos = loadTodos("data/todos.json");
    displayTodos(todos);
    return 0;
}
