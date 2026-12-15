#include "settings_style.h"

namespace mocktail {
namespace ui {
namespace {

// Night theme: always dark, neutral greys and one muted violet accent. Dialogs
// read the same variables, so they match.
constexpr char kWindowStyle[] = R"(
:root {
  --accent-bg-color: #5b4a9c; --accent-color: #a594e0; --accent-fg-color: #ffffff;
  --window-bg-color: #1f1f23; --window-fg-color: #e6e6ea;
  --view-bg-color: #1f1f23; --view-fg-color: #e6e6ea;
  --headerbar-bg-color: #1f1f23; --headerbar-backdrop-color: #1f1f23;
  --headerbar-fg-color: #e6e6ea;
  --sidebar-bg-color: #242429; --sidebar-backdrop-color: #242429;
  --sidebar-fg-color: #e6e6ea;
  --card-bg-color: #2a2a2e; --card-fg-color: #e6e6ea;
  --popover-bg-color: #313137; --popover-fg-color: #e6e6ea;
  --dialog-bg-color: #2a2a2e; --dialog-fg-color: #e6e6ea;
}
.navigation-sidebar > row { min-height: 44px; margin: 1px 6px; padding: 0 14px; }
.navigation-sidebar > row:selected {
  background-color: var(--accent-bg-color); color: #ffffff;
}
/* Every card: one fill, one edge, one radius. */
list.boxed-list, .card, .shelf-empty {
  box-shadow: inset 0 0 0 1px alpha(@window_fg_color, 0.07);
}
.shelf-empty {
  border-radius: 12px; background-color: var(--card-bg-color);
}
.version-pill {
  border-radius: 99px; padding: 2px 10px; min-height: 0;
  background-color: rgba(255, 255, 255, 0.07); font-size: smaller;
}
.version-pill .dot {
  min-width: 6px; min-height: 6px; border-radius: 99px;
  background-color: rgba(230, 230, 234, 0.4);
}
.version-pill.update { background-color: var(--accent-bg-color); color: #ffffff; }
.version-pill.update .dot { background-color: #ffffff; }
.about-name { font-size: 2em; font-weight: 700; }
.about-version { color: rgba(230, 230, 234, 0.6); }
.about-roblox {
  border-radius: 99px; padding: 2px 12px; font-size: smaller;
  background-color: rgba(255, 255, 255, 0.07);
}
.sidebar-title {
  font-size: 1.15em; text-shadow: 0 1px 2px alpha(black, 0.35); padding-left: 0;
}
.sidebar-logo { -gtk-icon-shadow: 0 1px 2px alpha(black, 0.35); }
.notice-bar {
  min-height: 54px; padding-right: 6px; background-color: var(--window-bg-color);
  box-shadow: inset 0 1px alpha(@window_fg_color, 0.1);
}
.status-badge {
  border-radius: 99px; padding: 2px 10px; font-weight: bold;
  font-size: smaller; background-color: alpha(@window_fg_color, 0.1);
}
.status-badge.ok {
  background-color: alpha(@success_color, 0.2); color: @success_color;
}
.status-badge.warn {
  background-color: alpha(@warning_color, 0.2); color: @warning_color;
}
.cursor-tile { padding: 4px 8px; }
.cursor-well {
  padding: 4px; border-radius: 8px;
  background-color: alpha(@window_fg_color, 0.07);
}
.cursor-well.empty { padding: 12px; color: alpha(@window_fg_color, 0.45); }
.status-badge.error {
  background-color: alpha(@error_color, 0.2); color: @error_color;
}
/* Launcher: one corner radius, 12px, for every card, tile, picture and
   button; only switches and the round Rejoin buttons differ. */
headerbar.over-banner { background: none; box-shadow: none; }
/* Home's banner. Its backdrop widget fades every background out at the bottom. */
.home-banner { min-height: 292px; }
.home-banner-fill {
  background-color: #26252c;
  background-image: linear-gradient(to bottom, alpha(#5b4a9c, 0.1),
                                    alpha(#5b4a9c, 0) 55%);
}
.home-banner-shade {
  background-image: linear-gradient(to right, alpha(#0e0e12, 0.72),
                                    alpha(#0e0e12, 0.15) 60%);
}
.home-top { margin-top: 58px; }
.home-wordmark {
  font-size: 2.4em; font-weight: 800; letter-spacing: -0.02em;
  text-shadow: 0 1px 2px alpha(black, 0.35);
}
.home-tagline { color: alpha(@window_fg_color, 0.68); }
.home-banner .caption-heading { color: alpha(@window_fg_color, 0.55); }
.home-status {
  padding: 5px 12px; border-radius: 99px; font-size: smaller; font-weight: 600;
  background-color: alpha(#100f16, 0.55);
  box-shadow: inset 0 0 0 1px alpha(white, 0.07);
}
.quick-strip { border-radius: 12px; background-color: alpha(white, 0.07); }
.status-dot { min-width: 9px; min-height: 9px; border-radius: 99px; }
.status-dot.ok { background-color: #57c38a; }
.status-dot.warn { background-color: #e5a50a; }
.quick-tile {
  padding: 10px 14px; min-height: 44px; background-color: alpha(#18171f, 0.9);
}
.quick-tile dropdown > button, .home-banner button, .join-card button,
.launcher-page button:not(.circular) { border-radius: 12px; }
.quick-edit { padding: 2px 10px; min-height: 0; }
.tile-row > flowboxchild { padding: 0; }
.quick-choice > button {
  margin: 0 -6px; padding: 2px 6px; min-height: 28px;
  background: none; box-shadow: none;
}
.quick-choice > button:hover { background-color: alpha(@window_fg_color, 0.08); }
.quick-choice > button > box { border-spacing: 4px; }
.shelf-empty { padding: 28px 16px; }
.server-art, .server-art-small {
  color: rgba(255, 255, 255, 0.85); font-weight: 800;
}
.server-art { border-radius: 12px; font-size: 2em; }
.server-art-small {
  min-width: 36px; min-height: 36px; border-radius: 12px; font-size: 0.85em;
}
.tint-0 { background-color: #3b3560; }
.tint-1 { background-color: #2f4a46; }
.tint-2 { background-color: #4a3a2a; }
.tint-3 { background-color: #2a3a4a; }
.tint-4 { background-color: #40304a; }
.tint-5 { background-color: #4a2f38; }
.server-badge {
  padding: 2px 8px; border-radius: 12px; font-size: smaller; font-weight: 700;
  background-color: rgba(0, 0, 0, 0.45); color: #e6e6ea;
}
.join-card { padding: 7px 7px 7px 10px; border-radius: 12px; }
.join-card entry { background: none; box-shadow: none; }
.launch-bar {
  min-height: 48px; padding: 14px 18px 14px 24px;
  background-color: var(--window-bg-color);
  box-shadow: inset 0 1px alpha(@window_fg_color, 0.1);
}
.launch-play {
  min-height: 44px; min-width: 148px; padding: 0 24px; border-radius: 12px;
  font-size: 1.1em; font-weight: 800;
}
)";

}  // namespace

const char* SettingsWindowStyle() {
  return kWindowStyle;
}

}  // namespace ui
}  // namespace mocktail
