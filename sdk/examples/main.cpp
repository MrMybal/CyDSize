#include <cydsize/scanner.hpp>
#include <iostream>
int wmain(int argc, wchar_t** argv) {
    if (argc != 2) { std::cerr << "Usage: cydsize-sdk-example DIRECTORY\n"; return 1; }
    try {
        cydsize::Scanner scanner;
        scanner.start(argv[1]);
        scanner.wait();
        scanner.visit([](const cydsize::ScanResult& result) {
            std::cout << cydsize::state_name(result.state) << ": " << cydsize::format_bytes(result.nodes[0].bytes) << '\n';
        });
        return 0;
    } catch (const std::exception& error) { std::cerr << error.what() << '\n'; return 1; }
}
