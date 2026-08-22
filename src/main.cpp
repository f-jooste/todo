#include "controllers/TodoController.h"
#include "views/TodoView.h"

int main() {
    enterFullScreenMode();
    runTodoApp("data/todos.json");
    exitFullScreenMode();
    return 0;
}
