#define CONVERT_VERSION "0.0.1"
#include<iostream>
#include<string>
#include"../src/level.hpp"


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
            case 'i':
                input = argv[++i];
                break;
            case 'o':
                output = argv[++i];
                break;
            case 't':
                mode = 1;
                break;
            case 'b':
                mode = 2;
                break;
            case 'h':
            case 'v':
                mode = 3;
                break;    
        }
    }
    
    if(mode == 0 || mode == 3 || input.length() == 0 || output.length() == 0) {
        std::cout << argv[0] << " v" << CONVERT_VERSION << "\n";
        std::cerr << "to use:\n\n";
        std::cerr << argv[0] << " -i input.lvl -o output.txt -t\n";
        std::cerr << argv[0] << " -i input.txt -o output.lvl -b\n";
        exit(EXIT_FAILURE);
    }
    
    if(mode == 1) {
        game::Level level;
        if(!level.loadLevel(input)) {
            std::cerr << "Error loading level: " << input << "\n";
            exit(EXIT_FAILURE);
        }
        if(level.saveLevelText(output)) {
            std::cout << "level saved as text: " <<  output << "\n";
        } else {
            std::cerr << "Error level " << output << " could not be saved.\n";
            return EXIT_FAILURE;
        }
    } else if (mode == 2) {
        game::Level level;
        if(!level.loadLevelText(input)) {
            std::cerr << "Error loading level text..\n";
            exit(EXIT_FAILURE);
        }
        if(level.saveLevel(output)) {
            std::cout << "Level saved as bin: " << output << "\n";
        } else {
            std::cerr << "Error level " << output << " could not be saved.\n";
            return EXIT_FAILURE;
        }
    }
    return 0;
}
