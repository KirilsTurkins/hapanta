#include "standard/storage/key_journal.hpp"
#include "standard/data/providers.hpp"

namespace hap::rt::lib {
// Only durable grants cross this boundary. In-memory storage, reads
// and conditional replacements are ordinary Hapanta equations.
HAP_STD(journal, Read) {
    return handle<KeyJournal>(a)->read(b);
}
HAP_STD(journal, Exchange) {
    return handle<KeyJournal>(a)->exchange(b);
}
} // namespace hap::rt::lib
