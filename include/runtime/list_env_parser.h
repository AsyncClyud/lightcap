#ifndef MOCKTAIL_RUNTIME_LIST_ENV_PARSER_H_
#define MOCKTAIL_RUNTIME_LIST_ENV_PARSER_H_

#include <cstddef>
#include <cstdint>

namespace mocktail {
namespace runtime {

// Comma/whitespace separated decimal/hex offsets.
bool OffsetListContains(const char* list, std::uintptr_t offset);

// Comma/whitespace separated indices and inclusive `start-stop` ranges.
bool IndexRangeListContains(const char* list, std::size_t index);

}  // namespace runtime
}  // namespace mocktail

#endif  // MOCKTAIL_RUNTIME_LIST_ENV_PARSER_H_
