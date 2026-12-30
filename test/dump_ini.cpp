// Writes ViceKeys' default vicekeys.ini to the path given on the command line, for desktop tests. GPL-3.0.
#include "../src/store.hpp"
#include <fstream>
int main(int c, char** v) {
    if (c < 2) return 1;
    std::ofstream f(v[1], std::ios::binary | std::ios::trunc);
    const std::string t = Store::original().text();
    f.write(t.data(), t.size());
    return f ? 0 : 1;
}
