#ifndef MOCKTAIL_RUNTIME_FIRST_LAUNCH_SIGN_IN_H_
#define MOCKTAIL_RUNTIME_FIRST_LAUNCH_SIGN_IN_H_

#include <memory>

#include "runtime/auth_runtime_composition.h"

namespace mocktail {
namespace services {
class AuthService;
class HttpClient;
}  // namespace services

namespace runtime {

class ProcessEnvironment;
class RuntimePaths;

// Opens the desktop sign-in helper when no saved session exists and native
// sign-in is disabled. On success `composition` is replaced with the
// authenticated runtime; otherwise the guest composition is left untouched.
void PromptFirstLaunchSignIn(
    const ProcessEnvironment& environment, const RuntimePaths& paths,
    services::AuthService& auth_service,
    const std::shared_ptr<services::HttpClient>& http_client,
    AuthRuntimeComposition* composition);

}  // namespace runtime
}  // namespace mocktail

#endif  // MOCKTAIL_RUNTIME_FIRST_LAUNCH_SIGN_IN_H_
