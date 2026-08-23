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

// Splits text into the raw text of each top-level {open...close} chunk,
// skipping over delimiters that appear inside string literals. Used both to
// split a JSON array of flat objects ('{', '}') and a JSON array of nested
// arrays ('[', ']').
std::vector<std::string> splitBalanced(const std::string& text, char open, char close) {
    std::vector<std::string> chunks;
    int depth = 0;
    bool inString = false;
    bool escaped = false;
    size_t chunkStart = 0;

    for (size_t i = 0; i < text.size(); ++i) {
        char c = text[i];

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
        } else if (c == open) {
            if (depth == 0) {
                chunkStart = i;
            }
            depth++;
        } else if (c == close) {
            depth--;
            if (depth == 0) {
                chunks.push_back(text.substr(chunkStart, i - chunkStart + 1));
            }
        }
    }

    return chunks;
}

std::vector<std::string> splitObjects(const std::string& json) {
    return splitBalanced(json, '{', '}');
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
            char next = object[i + 1];
            switch (next) {
                case 'n': value += '\n'; break;
                case 'r': value += '\r'; break;
                case 't': value += '\t'; break;
                default: value += next;
            }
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

// Locates "key": [...] and returns the matching bracketed substring
// (string-aware, so literal '[' / ']' inside a todo's title/notes don't
// throw off the match).
std::string extractArrayFieldText(const std::string& object, const std::string& key) {
    std::string needle = "\"" + key + "\"";
    size_t keyPos = object.find(needle);
    if (keyPos == std::string::npos) {
        return "";
    }

    size_t colonPos = object.find(':', keyPos + needle.size());
    if (colonPos == std::string::npos) {
        return "";
    }

    size_t bracketStart = object.find('[', colonPos);
    if (bracketStart == std::string::npos) {
        return "";
    }

    std::vector<std::string> chunks = splitBalanced(object.substr(bracketStart), '[', ']');
    return chunks.empty() ? "" : chunks.front();
}

std::string escapeString(const std::string& value) {
    std::string escaped;
    for (char c : value) {
        switch (c) {
            case '"': escaped += "\\\""; break;
            case '\\': escaped += "\\\\"; break;
            case '\n': escaped += "\\n"; break;
            case '\r': escaped += "\\r"; break;
            case '\t': escaped += "\\t"; break;
            default: escaped += c;
        }
    }
    return escaped;
}

std::vector<Todo> parseTodos(const std::string& json) {
    std::vector<Todo> todos;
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

std::string serializeTodoObject(const Todo& todo) {
    std::string object = "{\"id\": " + std::to_string(todo.id)
        + ", \"title\": \"" + escapeString(todo.title)
        + "\", \"notes\": \"" + escapeString(todo.notes)
        + "\", \"done\": " + (todo.done ? "true" : "false") + "}";
    return object;
}

std::string serializeTodos(const std::vector<Todo>& todos) {
    std::string json = "[\n";
    for (size_t i = 0; i < todos.size(); ++i) {
        json += "  " + serializeTodoObject(todos[i]);
        if (i + 1 < todos.size()) {
            json += ",";
        }
        json += "\n";
    }
    json += "]\n";
    return json;
}

std::string serializeTodosCompact(const std::vector<Todo>& todos) {
    std::string json = "[";
    for (size_t i = 0; i < todos.size(); ++i) {
        if (i > 0) {
            json += ",";
        }
        json += serializeTodoObject(todos[i]);
    }
    json += "]";
    return json;
}

std::vector<std::vector<Todo>> parseTodoSnapshots(const std::string& arrayText) {
    std::vector<std::vector<Todo>> snapshots;
    if (arrayText.size() < 2) {
        return snapshots;
    }
    std::string inner = arrayText.substr(1, arrayText.size() - 2);
    for (const std::string& snapshotText : splitBalanced(inner, '[', ']')) {
        snapshots.push_back(parseTodos(snapshotText));
    }
    return snapshots;
}

}  // namespace

std::vector<Todo> loadTodos(const std::string& filePath) {
    return parseTodos(readFile(filePath));
}

void saveTodos(const std::string& filePath, const std::vector<Todo>& todos) {
    std::ofstream file(filePath);
    file << serializeTodos(todos);
}

TodoHistory loadHistory(const std::string& filePath) {
    TodoHistory history;
    std::string json = readFile(filePath);
    if (json.empty()) {
        return history;
    }

    history.undoStack = parseTodoSnapshots(extractArrayFieldText(json, "undo"));
    history.redoStack = parseTodoSnapshots(extractArrayFieldText(json, "redo"));
    return history;
}

void saveHistory(const std::string& filePath, const TodoHistory& history) {
    std::ofstream file(filePath);

    file << "{\n  \"undo\": [";
    for (size_t i = 0; i < history.undoStack.size(); ++i) {
        if (i > 0) {
            file << ", ";
        }
        file << serializeTodosCompact(history.undoStack[i]);
    }
    file << "],\n  \"redo\": [";
    for (size_t i = 0; i < history.redoStack.size(); ++i) {
        if (i > 0) {
            file << ", ";
        }
        file << serializeTodosCompact(history.redoStack[i]);
    }
    file << "]\n}\n";
}
