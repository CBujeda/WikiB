#include "wikib/core/NaturalSort.hpp"

#include <cctype>

namespace wikib::core {

bool naturalLess(std::string_view a, std::string_view b) {
    std::size_t i = 0;
    std::size_t j = 0;

    while (i < a.size() && j < b.size()) {
        const unsigned char ca = static_cast<unsigned char>(a[i]);
        const unsigned char cb = static_cast<unsigned char>(b[j]);

        if (std::isdigit(ca) && std::isdigit(cb)) {
            std::size_t startA = i;
            while (i < a.size() && std::isdigit(static_cast<unsigned char>(a[i]))) ++i;
            std::size_t startB = j;
            while (j < b.size() && std::isdigit(static_cast<unsigned char>(b[j]))) ++j;

            std::string_view numA = a.substr(startA, i - startA);
            std::string_view numB = b.substr(startB, j - startB);

            // Strip leading zeros for numeric magnitude comparison
            std::string_view trimmedA = numA;
            while (trimmedA.size() > 1 && trimmedA.front() == '0') trimmedA.remove_prefix(1);
            std::string_view trimmedB = numB;
            while (trimmedB.size() > 1 && trimmedB.front() == '0') trimmedB.remove_prefix(1);

            if (trimmedA.size() != trimmedB.size()) {
                return trimmedA.size() < trimmedB.size();
            }
            if (trimmedA != trimmedB) {
                return trimmedA < trimmedB;
            }
            // Tie-breaker on original length if leading zeros differed
            if (numA.size() != numB.size()) {
                return numA.size() < numB.size();
            }
        } else {
            const int la = std::tolower(ca);
            const int lb = std::tolower(cb);
            if (la != lb) {
                return la < lb;
            }
            ++i;
            ++j;
        }
    }

    return a.size() < b.size();
}

} // namespace wikib::core
