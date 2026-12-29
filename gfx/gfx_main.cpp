#define VERSION_INFO "v0.1.0"
#include<iostream>
#include<string>
#include<filesystem>
#include "gfx_file.hpp"


int main(int argc, char **argv) {
    int mode = 0;
    std::string input, output;
    for(int i = 1; i < argc; ++i) {
        std::string option = argv[i];
        if(option.size() != 2 || option[0] != '-' ||
           ((option == "-i" || option == "-o") && i + 1 == argc))
            return EXIT_FAILURE;
        switch(option[1]) {
            default: return EXIT_FAILURE;
            case 'c':
                mode = 1;
                break;
            case 'e':
                mode = 2;
                break;
            case 'l':
                mode = 3;
                break;
            case 'i':
                input = argv[++i];
                break;
            case 'o':
                output = argv[++i];
                break;
            case 'h':
            case 'v':
                mode = 4;
                break;
        }
    }
    game::GfxTable table;
    if (mode == 1 && !input.empty() && !output.empty()) {
        game::GfxCompress writer;
        if (table.buildTable(input) && writer.open(output) && writer.compress(table))
            return EXIT_SUCCESS;
    } else if (mode == 2 && !input.empty() && !output.empty()) {
        game::GfxExtract reader;
        std::error_code error;
        std::filesystem::create_directories(output, error);
        if (!error && reader.open(input) && reader.extract(table, output)) return EXIT_SUCCESS;
    } else if (mode == 3 && !input.empty()) {
        game::GfxExtract reader;
        if (reader.open(input) && reader.list(table)) {
            std::cout << table.table.size() << " entries\n";
            return EXIT_SUCCESS;
        }
    } else {
        std::cout << argv[0] << " " << VERSION_INFO << "\n"
                  << "Use -c (compress), -e (extract), or -l (list) -i input [-o output]\n";
        return mode == 4 ? EXIT_SUCCESS : EXIT_FAILURE;
    }
    std::cerr << "Could not process " << input << "\n";
    return EXIT_FAILURE;
}
