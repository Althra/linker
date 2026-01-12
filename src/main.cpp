#include "Core/linker.h"
#include "Input/object_file.h"
#include "Input/archive_file.h"
#include <iostream>
#include <string>
#include <vector>
#include <memory> 

bool ends_with(const std::string& str, const std::string& suffix) {
    if (str.length() < suffix.length()) return false;
    return str.compare(str.length() - suffix.length(), suffix.length(), suffix) == 0;
}

int main(int argc, char** argv) {
    if (argc < 4) {
        std::cerr << "Usage: " << argv[0] << " -o <output> <input1> [input2 ...]" << std::endl;
        return 1;
    }

    std::string output_file;
    std::vector<std::string> input_files;

    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg == "-o") {
            if (i + 1 < argc) {
                output_file = argv[++i];
            } else {
                std::cerr << "Error: -o requires an argument" << std::endl;
                return 1;
            }
        } else {
            input_files.push_back(arg);
        }
    }

    if (output_file.empty()) {
        std::cerr << "Error: Output file not specified" << std::endl;
        return 1;
    }

    Linker linker;
    std::vector<std::unique_ptr<ObjectFile>> objects;
    std::vector<std::unique_ptr<ArchiveFile>> archives;

    try {
        for (const auto& file : input_files) {
            if (ends_with(file, ".a")) {
                auto ar = std::make_unique<ArchiveFile>(file);
                ar->load();
                linker.add_archive(ar.get());
                archives.push_back(std::move(ar));
            } else {
                auto obj = std::make_unique<ObjectFile>(file);
                obj->load();
                linker.add_object(obj.get());
                objects.push_back(std::move(obj));
            }
        }

        linker.link(output_file);
        std::cout << "Successfully linked " << output_file << std::endl;

    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << std::endl;
        return 1;
    }

    return 0;
}
