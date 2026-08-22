#include <cstdlib>
#include <filesystem>
#include <string>

#include "controllers/TodoController.h"
#include "views/TodoView.h"

namespace {

std::string resolveDataFilePath() {
    const char* home = std::getenv("HOME");
    std::filesystem::path dir = std::filesystem::path(home ? home : ".") / ".local" / "share" / "todo";
    std::filesystem::create_directories(dir);
    return (dir / "todos.json").string();
}

}  // namespace

int main() {
    std::string dataFilePath = resolveDataFilePath();

    enterFullScreenMode();
    enableRawMode();
    runTodoApp(dataFilePath);
    disableRawMode();
    exitFullScreenMode();
    return 0;
}
