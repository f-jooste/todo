#include <cstdlib>
#include <filesystem>
#include <string>

#include "controllers/TodoController.h"
#include "views/TodoView.h"

namespace {

std::filesystem::path resolveDataDir() {
    const char* home = std::getenv("HOME");
    std::filesystem::path dir = std::filesystem::path(home ? home : ".") / ".local" / "share" / "todo";
    std::filesystem::create_directories(dir);
    return dir;
}

}  // namespace

int main() {
    std::filesystem::path dataDir = resolveDataDir();
    std::string todosFilePath = (dataDir / "todos.json").string();
    std::string historyFilePath = (dataDir / "history.json").string();

    enterFullScreenMode();
    enableRawMode();
    installResizeHandler();
    runTodoApp(todosFilePath, historyFilePath);
    disableRawMode();
    exitFullScreenMode();
    return 0;
}
