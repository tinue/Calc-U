// main() of `calcu` and `calcu_test`: the
// products of the build come from the generated table products().
#include "Cli.hpp"
#include <iostream>
#include <string>
#include <vector>

std::vector<std::unique_ptr<calcu::harness::HarnessProduct>> products();

int main(int argc, char** argv) {
    std::vector<std::string> args(argv + 1, argv + argc);
    const int status = calcu::harness::cli::run(args, calcu::harness::cli::standardIo(), products());
    std::cout.flush();
    return status;
}
