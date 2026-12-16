#ifndef LIGHTCAP_PLUGINS_HELPER_SDK_SOURCE_H_
#define LIGHTCAP_PLUGINS_HELPER_SDK_SOURCE_H_

namespace lightcap::plugins::helper {

// lightcap:internal sets up console, timers and the call and event plumbing.
// lightcap:plugin is the module plugins import.
extern const char kInternalModule[];
extern const char kPluginModule[];

}

#endif
