#include "TodoStore.h"

#include <cctype>
#include <fstream>
#include <sstream>

namespace {

std::string readFile(const std::string& filePath) {
    std::ifstream file(filePath);
    if (!file) {
        return "";
    }
    std::ostringstream buffer;
    buffer << file.rdbuf();
    return buffer.str();
}

// Splits a JSON array of flat objects into the raw text of each {...} object,
// skipping over braces that appear inside string literals.
std::vector<std::string> splitObjects(const std::string& json) {
    std::vector<std::string> objects;
    int depth = 0;
    bool inString = false;
    bool escaped = false;
    size_t objectStart = 0;

    for (size_t i = 0; i < json.size(); ++i) {
        char c = json[i];

        if (inString) {
            if (escaped) {
                escaped = false;
            } else if (c == '\\') {
                escaped = true;
            } else if (c == '"') {
                inString = false;
            }
            continue;
        }

        if (c == '"') {
            inString = true;
        } else if (c == '{') {
            if (depth == 0) {
                objectStart = i;
            }
            depth++;
        } else if (c == '}') {
            depth--;
            if (depth == 0) {
                objects.push_back(json.substr(objectStart, i - objectStart + 1));
            }
        }
    }

    return objects;
}

std::string extractStringField(const std::string& object, const std::string& key) {
    std::string needle = "\"" + key + "\"";
    size_t keyPos = object.find(needle);
    if (keyPos == std::string::npos) {
        return "";
    }

    size_t colonPos = object.find(':', keyPos + needle.size());
    if (colonPos == std::string::npos) {
        return "";
    }

    size_t valueStart = object.find('"', colonPos);
    if (valueStart == std::string::npos) {
        return "";
    }
    valueStart++;

    std::string value;
    for (size_t i = valueStart; i < object.size(); ++i) {
        char c = object[i];
        if (c == '\\' && i + 1 < object.size()) {
            value += object[i + 1];
            i++;
        } else if (c == '"') {
            break;
        } else {
            value += c;
        }
    }

    return value;
}

int extractIntField(const std::string& object, const std::string& key) {
    std::string needle = "\"" + key + "\"";
    size_t keyPos = object.find(needle);
    if (keyPos == std::string::npos) {
        return 0;
    }

    size_t colonPos = object.find(':', keyPos + needle.size());
    if (colonPos == std::string::npos) {
        return 0;
    }

    size_t numStart = colonPos + 1;
    while (numStart < object.size() && std::isspace(static_cast<unsigned char>(object[numStart]))) {
        numStart++;
    }

    size_t numEnd = numStart;
    while (numEnd < object.size() &&
           (std::isdigit(static_cast<unsigned char>(object[numEnd])) || object[numEnd] == '-')) {
        numEnd++;
    }

    if (numEnd == numStart) {
        return 0;
    }

    return std::stoi(object.substr(numStart, numEnd - numStart));
}

bool extractBoolField(const std::string& object, const std::string& key) {
    std::string needle = "\"" + key + "\"";
    size_t keyPos = object.find(needle);
    if (keyPos == std::string::npos) {
        return false;
    }

    size_t colonPos = object.find(':', keyPos + needle.size());
    if (colonPos == std::string::npos) {
        return false;
    }

    size_t valueStart = colonPos + 1;
    while (valueStart < object.size() && std::isspace(static_cast<unsigned char>(object[valueStart]))) {
        valueStart++;
    }

    return object.compare(valueStart, 4, "true") == 0;
}

std::string escapeString(const std::string& value) {
    std::string escaped;
    for (char c : value) {
        if (c == '"' || c == '\\') {
            escaped += '\\';
        }
        escaped += c;
    }
    return escaped;
}

}  // namespace

std::vector<Todo> loadTodos(const std::string& filePath) {
    std::vector<Todo> todos;
    std::string json = readFile(filePath);

    for (const std::string& object : splitObjects(json)) {
        Todo todo;
        todo.id = extractIntField(object, "id");
        todo.title = extractStringField(object, "title");
        todo.notes = extractStringField(object, "notes");
        todo.done = extractBoolField(object, "done");
        todos.push_back(todo);
    }

    return todos;
}

void saveTodos(const std::string& filePath, const std::vector<Todo>& todos) {
    std::ofstream file(filePath);

    file << "[\n";
    for (size_t i = 0; i < todos.size(); ++i) {
        const Todo& todo = todos[i];
        file << "  {\"id\": " << todo.id
             << ", \"title\": \"" << escapeString(todo.title)
             << "\", \"notes\": \"" << escapeString(todo.notes)
             << "\", \"done\": " << (todo.done ? "true" : "false") << "}";
        if (i + 1 < todos.size()) {
            file << ",";
        }
        file << "\n";
    }
    file << "]\n";
}
