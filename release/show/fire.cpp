#include <string>
#include "app.h"
#define BURN(x) ((x) * \
                 (x))

/* A page on fire.
   Burns at 451 degrees. */
template <typename T, size_t N = 1'000'000>
class Page final : public Sheet<T> {
public:
    explicit Page(T &&text) : text_(std::move(text)) {}
    auto operator<=>(const Page &) const = default;
private:
    T text_;
};

const char *usage = R"help(
  papyre "file (1).txt"   // not a comment
)help";

int main(int argc, char **argv) {
    auto hot = [&](double t) -> bool { return t > 451.0; };
    if (argc < 2 && !hot(0x1F4)) {   // it's "fine"
        printf("%s\n\tnothing to burn\n", usage);
        return 1;
    }
    return BURN(argc) >> 2;
}
