#ifndef MOCKTAIL_RUNTIME_STARTUP_RESTART_H_
#define MOCKTAIL_RUNTIME_STARTUP_RESTART_H_

#include <atomic>
#include <filesystem>
#include <functional>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

#include "runtime/roblox_desktop_app_policy.h"

namespace mocktail {
namespace runtime {

class Environment;
struct LaunchCommand;

std::filesystem::path OtaPatchBackupDirectory(
    const std::filesystem::path& app_storage_file);
bool WasRestartedAfterOtaPatches(const Environment& environment);
bool WasSignedOutRestart(const Environment& environment);

// Watches for OTA patches the first launch writes. When they appear, asks for
// one restart so Roblox loads the patched UI.
class OtaPatchRestartWatch final {
 public:
  OtaPatchRestartWatch();
  ~OtaPatchRestartWatch();

  OtaPatchRestartWatch(const OtaPatchRestartWatch&) = delete;
  OtaPatchRestartWatch& operator=(const OtaPatchRestartWatch&) = delete;

  // `no_restart` runs on the watch's thread when it ends without asking for
  // the restart.
  void Start(std::filesystem::path app_storage_file,
             std::vector<OtaPatchSeed> patches,
             std::function<void()> no_restart);
  void Stop();
  bool restart_requested() const;

 private:
  std::atomic<bool> stop_{false};
  std::atomic<bool> restart_requested_{false};
  std::thread thread_;
};

// Restart state shared by account switching, OTA patching and the launcher.
void ConfigureRestartPaths(const std::filesystem::path& cookie_file,
                           const std::filesystem::path& app_storage_file);
void RequestAccountSwitchRestart(void* vm, bool signed_in);
bool AccountSwitchRestartRequested();

void SetLauncherLink(std::string_view link);
void ForgetLauncherLink();
void AddLauncherLink(LaunchCommand* command);

void RestartNightcap(bool after_ota_patches);

}  // namespace runtime
}  // namespace mocktail

#endif  // MOCKTAIL_RUNTIME_STARTUP_RESTART_H_
