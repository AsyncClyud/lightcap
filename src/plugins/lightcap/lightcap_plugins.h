#ifndef LIGHTCAP_PLUGINS_LIGHTCAP_PLUGINS_H_
#define LIGHTCAP_PLUGINS_LIGHTCAP_PLUGINS_H_

#include <cstdint>
#include <filesystem>
#include <memory>
#include <string_view>

#include <nlohmann/json.hpp>

#include "plugins/host.h"
#include "plugins/lightcap/game_phase_feed.h"
#include "plugins/lightcap/media_watcher.h"
#include "plugins/lightcap/panel_renderer.h"
#include "runtime/discord_rpc.h"
#include "runtime/environment.h"
#include "runtime/roblox_experience_presence.h"
#include "runtime/server_monitor.h"

namespace lightcap::plugins {

// Lightcap's side of the plugin host. Going out of scope sends session.stop
// and gives plugins up to 300 ms to finish.
class LightcapPlugins {
 public:
  LightcapPlugins(const mocktail::runtime::Environment& environment,
                  const std::filesystem::path& config_root,
                  const std::filesystem::path& config_file,
                  const std::filesystem::path& data_root,
                  std::int64_t account_user_id,
                  mocktail::runtime::DiscordRpcSession& discord,
                  mocktail::runtime::ServerMonitor& server);
  ~LightcapPlugins();
  LightcapPlugins(const LightcapPlugins&) = delete;
  LightcapPlugins& operator=(const LightcapPlugins&) = delete;

  void Publish(std::string_view event, const nlohmann::json& payload);

  // Queues game.phase for plugins, then calls `next`.
  mocktail::runtime::RobloxExperiencePresenceObserver observer(
      mocktail::runtime::RobloxExperiencePresenceObserver next);

 private:
  static void Notify(void* context, mocktail::runtime::RobloxExperiencePresencePhase phase,
                     const mocktail::runtime::RobloxExperienceLaunchRequest* request);
  ServiceReply Serve(const ServiceCall& call);

  std::filesystem::path config_file_;
  mocktail::runtime::DiscordRpcSession& discord_;
  mocktail::runtime::ServerMonitor& server_;
  mocktail::runtime::RobloxExperiencePresenceObserver next_;
  // Outlives host_, which draws through it.
  std::unique_ptr<PanelRenderer> panels_;
  std::unique_ptr<PluginHost> host_;
  // Destroyed before host_ shuts down.
  std::unique_ptr<GamePhaseFeed> feed_;
  std::unique_ptr<MediaWatcher> media_;
};

}

#endif
