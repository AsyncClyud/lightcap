#include "runtime/list_env_parser.h"

#include <cctype>
#include <cerrno>
#include <cstdlib>

namespace mocktail {
namespace runtime {

bool OffsetListContains(const char* list, std::uintptr_t offset) {
  if (list == nullptr || *list == '\0') {
    return false;
  }
  const char* cursor = list;
  while (*cursor != '\0') {
    while (*cursor == ',' ||
           std::isspace(static_cast<unsigned char>(*cursor))) {
      ++cursor;
    }
    if (*cursor == '\0') {
      break;
    }
    char* end = nullptr;
    errno = 0;
    unsigned long long parsed = std::strtoull(cursor, &end, 0);
    if (end == cursor) {
      break;
    }
    if (errno == 0 && static_cast<std::uintptr_t>(parsed) == offset) {
      return true;
    }
    cursor = end;
  }
  return false;
}

bool IndexRangeListContains(const char* list, std::size_t index) {
  if (list == nullptr || *list == '\0') {
    return false;
  }
  const char* cursor = list;
  while (*cursor != '\0') {
    while (*cursor == ',' ||
           std::isspace(static_cast<unsigned char>(*cursor))) {
      ++cursor;
    }
    if (*cursor == '\0') {
      break;
    }
    char* end = nullptr;
    unsigned long long start = std::strtoull(cursor, &end, 0);
    if (end == cursor) {
      break;
    }
    unsigned long long stop = start;
    cursor = end;
    if (*cursor == '-') {
      ++cursor;
      char* range_end = nullptr;
      stop = std::strtoull(cursor, &range_end, 0);
      if (range_end == cursor) {
        break;
      }
      cursor = range_end;
    }
    if (start <= index && index <= stop) {
      return true;
    }
    while (*cursor != '\0' && *cursor != ',') {
      ++cursor;
    }
  }
  return false;
}

}  // namespace runtime
}  // namespace mocktail
