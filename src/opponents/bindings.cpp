// The computer opponents. Where the rewritten functions sit in the original program.
#include "opponents/bindings.h"
#include "opponents/bind.h"
#include <vector>

namespace hgn::opponents {
std::span<const port::Binding> bindings() {
    static const std::vector<Binding> all = [] {
        std::vector<Binding> v;
        for (const auto part : {map_bindings(), mind_bindings(), task_bindings(), task_class_bindings(), proposition_bindings(), objective_bindings()}) v.insert(v.end(), part.begin(), part.end());
        return v;
    }();
    return all;
}
} // namespace hgn::opponents
