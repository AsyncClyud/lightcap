#include "first_launch_sign_in.h"

#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <mutex>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "runtime/environment.h"
#include "runtime/runtime_paths.h"
#include "runtime/webview_helper_launcher.h"
#include "services/http_client.h"

namespace mocktail {
namespace runtime {

void PromptFirstLaunchSignIn(
    const ProcessEnvironment& environment, const RuntimePaths& paths,
    services::AuthService& auth_service,
    const std::shared_ptr<services::HttpClient>& http_client,
    AuthRuntimeComposition* composition) {
  if (composition == nullptr ||
      composition->status != AuthRuntimeStatus::kGuest ||
      environment.Get("MOCKTAIL_GUEST") == "1" ||
      environment.Get("MOCKTAIL_SKIP_FIRST_LAUNCH_LOGIN") == "1") {
    return;
  }
  if (environment.Get("MOCKTAIL_NATIVE_LOGIN") != "0") {
    std::cout
        << "  [auth] native sign-in selected; opening Roblox welcome screen\n";
    return;
  }

  std::filesystem::path helper;
  const char* helper_override = std::getenv("MOCKTAIL_WEBVIEW_HELPER");
  if (helper_override != nullptr && helper_override[0] != '\0') {
    helper = helper_override;
  } else {
    std::error_code error;
    const std::filesystem::path executable =
        std::filesystem::read_symlink("/proc/self/exe", error);
    if (!error && !executable.empty()) {
      helper = executable.parent_path() / "mocktail_webview_helper";
    }
  }
  std::error_code exists_error;
  if (helper.empty() || !std::filesystem::exists(helper, exists_error)) {
    return;
  }

  std::cout
      << "\n======================================================\n"
      << "  First-Time Setup: Roblox Sign-In\n"
      << "======================================================\n"
      << "  [auth] no saved session found; opening desktop sign-in window...\n"
      << "  [auth] tip: you can use Quick Log In (QR code) or "
         "username/password\n"
      << "  [auth] (close the sign-in window to play as guest)\n\n";

  struct FirstLaunchContext {
    std::mutex mutex;
    std::string captured_cookie;
    bool finished = false;
  };
  auto context = std::make_shared<FirstLaunchContext>();

  WebViewHelperExitObserver exit_observer;
  exit_observer.context = context;
  exit_observer.on_exit = [](void* ctx) {
    auto* c = static_cast<FirstLaunchContext*>(ctx);
    std::lock_guard<std::mutex> lock(c->mutex);
    c->finished = true;
  };

  const auto launched = LaunchWebViewHelper(
      helper, "https://www.roblox.com/login", exit_observer);
  if (!launched || launched.process == nullptr) {
    return;
  }
  if (!launched.process->WaitUntilReady(std::chrono::milliseconds(5000))) {
    (void)launched.process->RequestClose();
    return;
  }
  (void)launched.process->SetRobloxCookie("");
  (void)launched.process->SetTitle("Roblox sign in");
  (void)launched.process->SetVisible(true);

  std::vector<WebViewHelperEvent> events;
  while (true) {
    {
      std::lock_guard<std::mutex> lock(context->mutex);
      if (context->finished) {
        break;
      }
    }
    if (launched.process->DrainEvents(&events)) {
      for (const auto& event : events) {
        if (event.type == WebViewHelperEventType::kRobloxCookie) {
          std::lock_guard<std::mutex> lock(context->mutex);
          context->captured_cookie = event.payload;
          (void)launched.process->RequestClose();
          break;
        }
      }
      events.clear();
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(30));
  }

  if (!context->captured_cookie.empty()) {
    if (PersistRobloxCookie(paths.cookie_file(), context->captured_cookie)) {
      AuthRuntimeComposition new_comp =
          ComposeAuthRuntime(environment, paths, auth_service, http_client);
      if (new_comp.status == AuthRuntimeStatus::kAuthenticated) {
        *composition = std::move(new_comp);
        std::cout << "  [auth] desktop sign-in successful; launching "
                     "authenticated session\n";
      }
    }
  } else {
    std::cout
        << "  [auth] desktop sign-in window closed; continuing as guest\n";
  }
}

}  // namespace runtime
}  // namespace mocktail
