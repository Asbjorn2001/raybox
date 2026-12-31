#include <utils.h>

namespace utils {


std::string file2string(const std::string filePath) {
    std::ifstream file(filePath);

    if (!file.is_open())
        std::cerr << "Error: Could not open the file.\n";

    std::stringstream buffer;
    buffer << file.rdbuf();
    return buffer.str();
}

};
