#include "startup_restart.h"

#include <signal.h>
#include <unistd.h>

#include <algorithm>
#include <cerrno>
#include <chrono>
#include <filesystem>
#include <iostream>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "jnivm/jnivm.h"
#include "runtime/environment.h"
#include "runtime/launcher.h"
#include "runtime/owned_pthread.h"
#include "runtime/roblox_app_storage.h"
#include "runtime/roblox_cookie_store.h"
#include "runtime/roblox_desktop_app_policy.h"
#include "runtime/running_instance.h"

namespace mocktail {
namespace runtime {
namespace {

constexpr char kOtaRestartedVariable[] = "MOCKTAIL_OTA_RESTARTED";
constexpr char kSignedOutRestartVariable[] = "MOCKTAIL_SIGNED_OUT_RESTART";

std::atomic<bool> g_account_switch_pending{false};
std::atomic<bool> g_account_switch_restart{false};
std::atomic<bool> g_signed_out_restart{false};
std::filesystem::path g_account_cookie_file;
std::filesystem::path g_app_storage_file;

void SecureErase(char* data, std::size_t size) {
  volatile char* bytes = data;
  for (std::size_t index = 0; bytes != nullptr && index < size; ++index) {
    bytes[index] = '\0';
  }
}

// A link the launcher started this run with. The argv copy is zeroed after
// parsing, so restarts before the join add it back from here.
std::string g_launcher_link;

}  // namespace

std::filesystem::path OtaPatchBackupDirectory(
    const std::filesystem::path& app_storage_file) {
  return app_storage_file.parent_path().parent_path() / "OTAPatchBackups";
}

bool WasRestartedAfterOtaPatches(const Environment& environment) {
  return environment.Get(kOtaRestartedVariable) == "1";
}

bool WasSignedOutRestart(const Environment& environment) {
  return environment.Get(kSignedOutRestartVariable) == "1";
}

OtaPatchRestartWatch::OtaPatchRestartWatch() = default;

OtaPatchRestartWatch::~OtaPatchRestartWatch() {
  Stop();
}

void OtaPatchRestartWatch::Start(std::filesystem::path app_storage_file,
                                 std::vector<OtaPatchSeed> patches,
                                 std::function<void()> no_restart) {
  thread_ = std::thread([this, app_storage_file = std::move(app_storage_file),
                         patches = std::move(patches),
                         no_restart = std::move(no_restart)] {
    const std::filesystem::path backups =
        OtaPatchBackupDirectory(app_storage_file);
    const auto deadline =
        std::chrono::steady_clock::now() + std::chrono::seconds(30);
    while (!stop_ && std::chrono::steady_clock::now() < deadline) {
      std::this_thread::sleep_for(std::chrono::milliseconds(250));
      if (CountUnrecordedOtaPatches(app_storage_file, backups, patches) == 0) {
        continue;
      }
      const auto settle =
          std::chrono::steady_clock::now() + std::chrono::seconds(3);
      while (!stop_ && std::chrono::steady_clock::now() < settle) {
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
      }
      if (stop_) {
        break;
      }
      restart_requested_ = true;
      std::cout << "  [runtime] restarting once to load the Roblox UI "
                   "downloaded on first launch\n"
                << std::flush;
      kill(getpid(), SIGTERM);
      return;
    }
    no_restart();
  });
}

void OtaPatchRestartWatch::Stop() {
  stop_ = true;
  if (thread_.joinable()) {
    thread_.join();
  }
}

bool OtaPatchRestartWatch::restart_requested() const {
  return restart_requested_;
}

void ConfigureRestartPaths(const std::filesystem::path& cookie_file,
                           const std::filesystem::path& app_storage_file) {
  g_account_cookie_file = cookie_file;
  g_app_storage_file = app_storage_file;
}

void RequestAccountSwitchRestart(void* vm, bool signed_in) {
  if (g_account_switch_pending.exchange(true)) {
    return;
  }
  if (signed_in) {
    const auto since =
        std::filesystem::file_time_type::clock::now() - std::chrono::seconds(2);
    const bool started =
        StartDetachedThread([app_storage = g_app_storage_file, since] {
          const SavedAccountBlob result = WaitForSavedRobloxAccountBlob(
              app_storage, since, std::chrono::seconds(5));
          std::cout << "  [auth] account switched; account blob "
                    << (result.saved ? "saved" : "not saved")
                    << " length=" << result.blob.size()
                    << "; restarting signed in as the new account\n"
                    << std::flush;
          g_account_switch_restart = true;
          kill(getpid(), SIGTERM);
        });
    if (!started) {
      std::cout << "  [auth] account switched; restarting without waiting "
                   "for the account blob\n"
                << std::flush;
      g_account_switch_restart = true;
      kill(getpid(), SIGTERM);
    }
    return;
  }
  g_account_switch_restart = true;
  g_signed_out_restart = true;
  // Stops new saves and finishes a queued one first, so it cannot write the
  // sign-in back after it is removed below.
  if (vm != nullptr) static_cast<jnivm::VM*>(vm)->ClearRobloxCredentialSink();
  std::error_code error;
  std::filesystem::remove(g_account_cookie_file, error);
  if (error) {
    std::cerr << "  [auth] signed out, but the saved sign-in could not be "
                 "removed: "
              << error.message() << '\n';
  }
  // With auth.use_libsecret the sign-in lives in the keyring, not the file.
  const auto secrets = OpenRobloxSecretStore();
  if (secrets->enabled()) {
    (void)secrets->Clear(g_account_cookie_file);
    StoredCookie left = secrets->Load(g_account_cookie_file);
    if (left.status == StoredCookieStatus::kFound) {
      std::cerr << "  [auth] signed out, but the keyring sign-in could not be "
                   "removed\n";
    }
    SecureErase(left.value.data(), left.value.size());
  }
  std::cout << "  [auth] signed out; restarting at the Roblox sign-in "
               "screen\n";
  std::cout << std::flush;
  kill(getpid(), SIGTERM);
}

bool AccountSwitchRestartRequested() {
  return g_account_switch_restart;
}

void SetLauncherLink(std::string_view link) {
  g_launcher_link = link;
}

void AddLauncherLink(LaunchCommand* command) {
  if (!g_launcher_link.empty()) command->arguments.push_back(g_launcher_link);
}

void ForgetLauncherLink() {
  SecureErase(g_launcher_link.data(), g_launcher_link.size());
  g_launcher_link.clear();
}

void RestartLightcap(bool after_ota_patches) {
  std::optional<LaunchCommand> command = ReadLaunchCommand(getpid());
  if (!command.has_value() || command->environment.empty()) {
    std::cerr << "  [runtime] cannot read this launch, so no restart\n";
    return;
  }
  if (after_ota_patches) {
    command->environment.push_back(std::string(kOtaRestartedVariable) + "=1");
    AddLauncherLink(&*command);
  }
  std::vector<std::string>& environment = command->environment;
  const std::string signed_out_prefix =
      std::string(kSignedOutRestartVariable) + "=";
  environment.erase(
      std::remove_if(
          environment.begin(), environment.end(),
          [&](const std::string& variable) {
            return variable.rfind(signed_out_prefix, 0) == 0 ||
                   (g_account_switch_restart &&
                    (variable.rfind("MOCKTAIL_ROBLOX_COOKIES=", 0) == 0 ||
                     variable.rfind("MOCKTAIL_COOKIE_FILE=", 0) == 0));
          }),
      environment.end());
  if (g_signed_out_restart) {
    environment.push_back(signed_out_prefix + "1");
  }
  lightcap::launcher::AddSkipLauncher(&environment, nullptr);
  std::cout.flush();
  std::cerr.flush();
  std::string error;
  if (!ReplaceProcess("/proc/self/exe", *command, &error)) {
    std::cerr << "  [runtime] restart failed: " << error << '\n';
  }
}

}  // namespace runtime
}  // namespace mocktail
