#ifndef NIGHTCAP_GRAPHICS_OVERLAY_LAYER_SLOTS_H_
#define NIGHTCAP_GRAPHICS_OVERLAY_LAYER_SLOTS_H_

#include <array>
#include <cstdint>

#include "mocktail/graphics/text_overlay_frame.h"

namespace mocktail::graphics {

using OverlaySlots = std::array<std::uint32_t, kNightcapTextOverlayMaxLayers>;

// A layer keeps the slot already holding its revision, so reordering layers
// never re-uploads; new revisions take the slots nothing this frame holds.
// `held` is each slot's cached revision (0 when empty).
inline OverlaySlots AssignOverlaySlots(
    const std::array<std::uint64_t, kNightcapTextOverlayMaxLayers>& held,
    const MocktailTextOverlayFrameInfo* frames, std::uint32_t count) {
  constexpr std::uint32_t kNone = kNightcapTextOverlayMaxLayers;
  OverlaySlots slots;
  slots.fill(kNone);
  std::array<bool, kNightcapTextOverlayMaxLayers> taken{};
  for (std::uint32_t i = 0; i < count; ++i) {
    for (std::uint32_t slot = 0; slot < kNone; ++slot) {
      if (!taken[slot] && held[slot] != 0 && held[slot] == frames[i].revision) {
        slots[i] = slot;
        taken[slot] = true;
        break;
      }
    }
  }
  std::uint32_t next = 0;
  for (std::uint32_t i = 0; i < count; ++i) {
    if (slots[i] != kNone) continue;
    while (taken[next]) ++next;
    slots[i] = next;
    taken[next] = true;
  }
  return slots;
}

// Keeps the visible layers whose RGBA8 storage fits the remaining budget,
// preserving bottom-to-top order. `dropped` reports whether any layer was
// left out so the caller can surface a failure without drawing over budget.
inline std::uint32_t TrimOverlayLayersToBudget(
    MocktailTextOverlayFrameInfo* frames, std::uint32_t count,
    std::uint64_t budget_bytes, bool* dropped) {
  if (dropped != nullptr) *dropped = false;
  std::uint32_t accepted = 0;
  std::uint64_t total = 0;
  for (std::uint32_t i = 0; i < count; ++i) {
    const std::uint64_t bytes = frames[i].rgba_bytes;
    if (bytes > budget_bytes - total) {
      if (dropped != nullptr) *dropped = true;
      continue;
    }
    total += bytes;
    frames[accepted++] = frames[i];
  }
  return accepted;
}

}  // namespace mocktail::graphics

#endif
