#include "runtime/system_info.h"

#include <dlfcn.h>
#include <sys/utsname.h>
#include <unistd.h>

#include <EGL/egl.h>

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

#define VK_NO_PROTOTYPES
#include <vulkan/vulkan_core.h>

namespace mocktail {
namespace runtime {
namespace {

std::string Trim(std::string value) {
  const auto first = std::find_if_not(value.begin(), value.end(), [](char c) {
    return std::isspace(static_cast<unsigned char>(c)) != 0;
  });
  const auto last = std::find_if_not(value.rbegin(), value.rend(), [](char c) {
                      return std::isspace(static_cast<unsigned char>(c)) != 0;
                    }).base();
  if (first >= last) return {};
  value = std::string(first, last);
  for (char& character : value) {
    const unsigned char byte = static_cast<unsigned char>(character);
    if (character == '"' || std::iscntrl(byte) != 0) character = ' ';
  }
  return value;
}

std::optional<std::string> ReadFirstLine(const std::filesystem::path& path) {
  std::ifstream input(path);
  std::string value;
  if (!std::getline(input, value)) return std::nullopt;
  value = Trim(std::move(value));
  return value.empty() ? std::nullopt
                       : std::optional<std::string>(std::move(value));
}

std::optional<std::string> ReadKey(const std::filesystem::path& path,
                                   std::string_view key) {
  std::ifstream input(path);
  std::string line;
  while (std::getline(input, line)) {
    const std::size_t separator = line.find('=');
    if (separator == std::string::npos ||
        line.compare(0, separator, key) != 0 || separator != key.size()) {
      continue;
    }
    std::string value = Trim(line.substr(separator + 1));
    if (!value.empty()) return value;
  }
  return std::nullopt;
}

std::string OsName(const utsname& system) {
  std::ifstream input("/etc/os-release");
  std::string line;
  while (std::getline(input, line)) {
    constexpr std::string_view kPretty = "PRETTY_NAME=";
    if (line.compare(0, kPretty.size(), kPretty) == 0) {
      std::string value = Trim(line.substr(kPretty.size()));
      if (value.size() >= 2 &&
          ((value.front() == '"' && value.back() == '"') ||
           (value.front() == '\'' && value.back() == '\''))) {
        value = value.substr(1, value.size() - 2);
      }
      if (!value.empty()) return value;
    }
  }
  return system.sysname;
}

std::string CpuModel() {
  std::ifstream input("/proc/cpuinfo");
  std::string fallback;
  std::string line;
  while (std::getline(input, line)) {
    const std::size_t separator = line.find(':');
    if (separator == std::string::npos) continue;
    const std::string key = Trim(line.substr(0, separator));
    std::string value = Trim(line.substr(separator + 1));
    if (value.empty()) continue;
    if (key == "model name") return value;
    if (fallback.empty() && (key == "Hardware" || key == "Processor")) {
      fallback = std::move(value);
    }
  }
  if (!fallback.empty()) return fallback;
  return ReadFirstLine("/sys/devices/soc0/machine").value_or("unknown");
}

unsigned int CpuThreads() {
  unsigned int threads = std::thread::hardware_concurrency();
  if (threads != 0) return threads;
  std::ifstream input("/proc/cpuinfo");
  std::string line;
  unsigned int count = 0;
  while (std::getline(input, line)) {
    if (line.compare(0, 10, "processor:") == 0) ++count;
  }
  return count;
}

std::string TotalMemory() {
  std::ifstream input("/proc/meminfo");
  std::string key;
  std::uint64_t kibibytes = 0;
  while (input >> key) {
    if (key == "MemTotal:") {
      if (!(input >> kibibytes)) break;
      char text[64] = {};
      if (kibibytes >= 1024ULL * 1024ULL) {
        std::snprintf(text, sizeof(text), "%.1f GiB",
                      static_cast<double>(kibibytes) / (1024.0 * 1024.0));
      } else {
        std::snprintf(text, sizeof(text), "%.0f MiB",
                      static_cast<double>(kibibytes) / 1024.0);
      }
      return text;
    }
    input.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
  }
  return "Unavailable";
}

std::string HexId(std::optional<std::string> value) {
  if (!value.has_value()) return {};
  std::string result = Trim(std::move(*value));
  if (result.size() > 2 && result[0] == '0' &&
      (result[1] == 'x' || result[1] == 'X')) {
    result.erase(0, 2);
  }
  std::transform(result.begin(), result.end(), result.begin(), [](char c) {
    return static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  });
  if (result.size() != 4 ||
      !std::all_of(result.begin(), result.end(), [](char c) {
        return std::isxdigit(static_cast<unsigned char>(c)) != 0;
      })) {
    return {};
  }
  return result;
}

struct PciName {
  std::string vendor;
  std::string device;
};

PciName FindPciName(std::string_view vendor_id, std::string_view device_id) {
  constexpr std::string_view kDatabases[] = {
      "/usr/share/hwdata/pci.ids",
      "/usr/share/misc/pci.ids",
      "/usr/share/pci.ids",
  };
  for (const std::string_view database : kDatabases) {
    std::ifstream input{std::string(database)};
    if (!input) continue;
    PciName result;
    bool matching_vendor = false;
    std::string line;
    while (std::getline(input, line)) {
      if (line.empty() || line[0] == '#') continue;
      if (line[0] != '\t') {
        if (matching_vendor) break;
        if (line.size() >= 6 && line.substr(0, 4) == vendor_id &&
            line[4] == ' ' && line[5] == ' ') {
          matching_vendor = true;
          result.vendor = Trim(line.substr(6));
        }
        continue;
      }
      if (!matching_vendor || line.size() < 7 || line[1] == '\t') continue;
      if (line.substr(1, 4) == device_id && line[5] == ' ' && line[6] == ' ') {
        result.device = Trim(line.substr(7));
        return result;
      }
    }
    if (!result.vendor.empty()) return result;
  }
  return {};
}

std::string PciVendorFallback(std::string_view vendor_id) {
  if (vendor_id == "1002") return "AMD";
  if (vendor_id == "10de") return "NVIDIA";
  if (vendor_id == "8086") return "Intel";
  if (vendor_id == "13b5") return "Arm";
  if (vendor_id == "5143") return "Qualcomm";
  if (vendor_id == "14e4") return "Broadcom";
  if (vendor_id == "1af4") return "Virtio";
  if (vendor_id == "15ad") return "VMware";
  return "PCI " + std::string(vendor_id);
}

bool DeviceNodeName(std::string_view name, std::string_view prefix) {
  if (name.size() <= prefix.size() || name.substr(0, prefix.size()) != prefix) {
    return false;
  }
  return std::all_of(
      name.begin() + static_cast<std::ptrdiff_t>(prefix.size()), name.end(),
      [](char character) {
        return std::isdigit(static_cast<unsigned char>(character)) != 0;
      });
}

void DetectGraphics(std::string* devices, std::string* drivers) {
  *devices = "Unavailable";
  drivers->clear();
  std::error_code error;
  std::vector<std::filesystem::path> render_nodes;
  std::vector<std::filesystem::path> card_nodes;
  for (std::filesystem::directory_iterator iterator("/sys/class/drm", error),
       end;
       !error && iterator != end; iterator.increment(error)) {
    const std::string name = iterator->path().filename().string();
    if (DeviceNodeName(name, "renderD")) {
      render_nodes.push_back(iterator->path());
    } else if (DeviceNodeName(name, "card")) {
      card_nodes.push_back(iterator->path());
    }
  }
  std::vector<std::filesystem::path>& nodes =
      render_nodes.empty() ? card_nodes : render_nodes;
  std::sort(nodes.begin(), nodes.end());

  std::vector<std::string> seen;
  std::vector<std::string> names;
  std::vector<std::string> driver_names;
  for (const auto& node : nodes) {
    error.clear();
    const std::filesystem::path device =
        std::filesystem::canonical(node / "device", error);
    if (error) continue;
    const std::string identity = device.string();
    if (std::find(seen.begin(), seen.end(), identity) != seen.end()) continue;
    seen.push_back(identity);

    error.clear();
    std::string driver = std::filesystem::read_symlink(device / "driver", error)
                             .filename()
                             .string();
    if (driver.empty()) {
      driver = ReadKey(device / "uevent", "DRIVER").value_or("unknown");
    }
    const std::string vendor_id = HexId(ReadFirstLine(device / "vendor"));
    const std::string device_id = HexId(ReadFirstLine(device / "device"));
    std::string name =
        ReadFirstLine(device / "product_name").value_or(std::string());
    if (name.empty() && !vendor_id.empty() && !device_id.empty()) {
      const PciName pci = FindPciName(vendor_id, device_id);
      const std::string vendor =
          pci.vendor.empty() ? PciVendorFallback(vendor_id) : pci.vendor;
      name = vendor +
             (pci.device.empty() ? " device " + device_id : " " + pci.device);
    }
    if (name.empty()) name = driver;
    names.push_back(Trim(std::move(name)));
    driver_names.push_back(Trim(std::move(driver)));
  }

  if (names.empty()) return;
  devices->clear();
  for (std::size_t index = 0; index < names.size(); ++index) {
    if (index != 0) {
      *devices += "; ";
      *drivers += "; ";
    }
    *devices += names[index];
    *drivers += driver_names[index];
  }
}

void CopyPhysicalDeviceName(const VkPhysicalDeviceProperties& properties,
                            std::string* name) {
  const std::size_t size = strnlen(properties.deviceName,
                                   VK_MAX_PHYSICAL_DEVICE_NAME_SIZE);
  const std::string value = Trim(
      std::string(properties.deviceName, properties.deviceName + size));
  if (!value.empty() && value != "Unavailable") *name = value;
}

void DetectVulkan(std::string* version, std::string* device_name) {
  *version = "Unavailable";
  device_name->clear();
  void* loader = dlopen("libvulkan.so.1", RTLD_NOW | RTLD_LOCAL);
  if (loader == nullptr) return;
  const auto get_proc = reinterpret_cast<PFN_vkGetInstanceProcAddr>(
      dlsym(loader, "vkGetInstanceProcAddr"));
  if (get_proc == nullptr) {
    dlclose(loader);
    return;
  }
  std::uint32_t loader_version = VK_API_VERSION_1_0;
  auto enumerate_version = reinterpret_cast<PFN_vkEnumerateInstanceVersion>(
      dlsym(loader, "vkEnumerateInstanceVersion"));
  if (enumerate_version == nullptr) {
    enumerate_version = reinterpret_cast<PFN_vkEnumerateInstanceVersion>(
        get_proc(VK_NULL_HANDLE, "vkEnumerateInstanceVersion"));
  }
  if (enumerate_version != nullptr) {
    std::uint32_t found = 0;
    if (enumerate_version(&found) == VK_SUCCESS && found != 0) {
      loader_version = found;
    }
  }
  std::string text = FormatVulkanVersion(loader_version);

  const auto create_instance = reinterpret_cast<PFN_vkCreateInstance>(
      get_proc(VK_NULL_HANDLE, "vkCreateInstance"));
  if (create_instance != nullptr) {
    VkApplicationInfo application{};
    application.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
    application.pApplicationName = "Lightcap";
    application.applicationVersion = 1;
    application.pEngineName = "Lightcap";
    application.engineVersion = 1;
    application.apiVersion = VK_API_VERSION_1_0;
    VkInstanceCreateInfo info{};
    info.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
    info.pApplicationInfo = &application;
    VkInstance instance = VK_NULL_HANDLE;
    if (create_instance(&info, nullptr, &instance) == VK_SUCCESS &&
        instance != VK_NULL_HANDLE) {
      const auto enumerate = reinterpret_cast<PFN_vkEnumeratePhysicalDevices>(
          get_proc(instance, "vkEnumeratePhysicalDevices"));
      const auto properties =
          reinterpret_cast<PFN_vkGetPhysicalDeviceProperties>(
              get_proc(instance, "vkGetPhysicalDeviceProperties"));
      const auto destroy_instance = reinterpret_cast<PFN_vkDestroyInstance>(
          get_proc(instance, "vkDestroyInstance"));
      std::uint32_t count = 0;
      if (enumerate != nullptr && properties != nullptr &&
          enumerate(instance, &count, nullptr) >= VK_SUCCESS && count > 0) {
        std::vector<VkPhysicalDevice> devices(count);
        if (enumerate(instance, &count, devices.data()) >= VK_SUCCESS) {
          VkPhysicalDevice chosen = devices.front();
          for (const VkPhysicalDevice physical : devices) {
            VkPhysicalDeviceProperties candidate{};
            properties(physical, &candidate);
            if (candidate.deviceType != VK_PHYSICAL_DEVICE_TYPE_CPU) {
              chosen = physical;
              break;
            }
          }
          VkPhysicalDeviceProperties found{};
          properties(chosen, &found);
          CopyPhysicalDeviceName(found, device_name);
          if (found.apiVersion != 0) {
            text += " (driver " +
                    FormatVulkanVersion(found.apiVersion) + ")";
          }
        }
      }
      if (destroy_instance != nullptr) destroy_instance(instance, nullptr);
    }
  }
  *version = std::move(text);
  dlclose(loader);
}

void DetectOpenGL(std::string* version, std::string* renderer) {
  *version = "Unavailable";
  renderer->clear();
  void* library = dlopen("libEGL.so.1", RTLD_NOW | RTLD_LOCAL);
  if (library == nullptr) return;
  const auto get_display =
      reinterpret_cast<EGLDisplay (*)(EGLNativeDisplayType)>(
          dlsym(library, "eglGetDisplay"));
  const auto initialize =
      reinterpret_cast<EGLBoolean (*)(EGLDisplay, EGLint*, EGLint*)>(
          dlsym(library, "eglInitialize"));
  const auto terminate =
      reinterpret_cast<EGLBoolean (*)(EGLDisplay)>(dlsym(library, "eglTerminate"));
  const auto bind_api =
      reinterpret_cast<EGLBoolean (*)(EGLenum)>(dlsym(library, "eglBindAPI"));
  const auto choose_config =
      reinterpret_cast<EGLBoolean (*)(EGLDisplay, const EGLint*, EGLConfig*,
                                     EGLint, EGLint*)>(
          dlsym(library, "eglChooseConfig"));
  const auto create_surface =
      reinterpret_cast<EGLSurface (*)(EGLDisplay, EGLConfig, const EGLint*)>(
          dlsym(library, "eglCreatePbufferSurface"));
  const auto destroy_surface =
      reinterpret_cast<EGLBoolean (*)(EGLDisplay, EGLSurface)>(
          dlsym(library, "eglDestroySurface"));
  const auto create_context =
      reinterpret_cast<EGLContext (*)(EGLDisplay, EGLConfig, EGLContext,
                                     const EGLint*)>(
          dlsym(library, "eglCreateContext"));
  const auto destroy_context =
      reinterpret_cast<EGLBoolean (*)(EGLDisplay, EGLContext)>(
          dlsym(library, "eglDestroyContext"));
  const auto make_current =
      reinterpret_cast<EGLBoolean (*)(EGLDisplay, EGLSurface, EGLSurface,
                                     EGLContext)>(
          dlsym(library, "eglMakeCurrent"));
  const auto get_proc_address =
      reinterpret_cast<void* (*)(const char*)>(dlsym(library, "eglGetProcAddress"));
  if (get_display == nullptr || initialize == nullptr || terminate == nullptr ||
      bind_api == nullptr || choose_config == nullptr ||
      create_surface == nullptr || destroy_surface == nullptr ||
      create_context == nullptr || destroy_context == nullptr ||
      make_current == nullptr || get_proc_address == nullptr) {
    dlclose(library);
    return;
  }
  const EGLDisplay display = get_display(EGL_DEFAULT_DISPLAY);
  if (display == EGL_NO_DISPLAY) {
    dlclose(library);
    return;
  }
  EGLint major = 0;
  EGLint minor = 0;
  if (!initialize(display, &major, &minor)) {
    dlclose(library);
    return;
  }
  EGLSurface surface = EGL_NO_SURFACE;
  EGLContext context = EGL_NO_CONTEXT;
  if (bind_api(EGL_OPENGL_ES_API)) {
    const EGLint config_attributes[] = {
        EGL_SURFACE_TYPE, EGL_PBUFFER_BIT,
        EGL_RENDERABLE_TYPE, EGL_OPENGL_ES2_BIT,
        EGL_RED_SIZE, 8,
        EGL_GREEN_SIZE, 8,
        EGL_BLUE_SIZE, 8,
        EGL_NONE,
    };
    EGLConfig config = nullptr;
    EGLint count = 0;
    if (choose_config(display, config_attributes, &config, 1, &count) &&
        count > 0) {
      const EGLint surface_attributes[] = {EGL_WIDTH, 1, EGL_HEIGHT, 1,
                                           EGL_NONE};
      surface = create_surface(display, config, surface_attributes);
      if (surface != EGL_NO_SURFACE) {
        const EGLint context3[] = {EGL_CONTEXT_CLIENT_VERSION, 3, EGL_NONE};
        const EGLint context2[] = {EGL_CONTEXT_CLIENT_VERSION, 2, EGL_NONE};
        context = create_context(display, config, EGL_NO_CONTEXT, context3);
        if (context == EGL_NO_CONTEXT) {
          context = create_context(display, config, EGL_NO_CONTEXT, context2);
        }
      }
    }
  }
  if (context != EGL_NO_CONTEXT && surface != EGL_NO_SURFACE &&
      make_current(display, surface, surface, context)) {
    using GetString = const unsigned char* (*)(unsigned int);
    auto get_string = reinterpret_cast<GetString>(
        get_proc_address("glGetString"));
    if (get_string == nullptr) {
      if (void* gles = dlopen("libGLESv2.so.2", RTLD_NOW | RTLD_LOCAL)) {
        get_string = reinterpret_cast<GetString>(dlsym(gles, "glGetString"));
      }
    }
    if (get_string != nullptr) {
      constexpr unsigned int kGlVersion = 0x1F02;
      constexpr unsigned int kGlRenderer = 0x1F01;
      const auto value = get_string(kGlVersion);
      const auto name = get_string(kGlRenderer);
      if (value != nullptr) {
        *version = reinterpret_cast<const char*>(value);
      }
      if (name != nullptr) {
        *renderer = reinterpret_cast<const char*>(name);
      }
    }
    make_current(display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
  }
  if (context != EGL_NO_CONTEXT) destroy_context(display, context);
  if (surface != EGL_NO_SURFACE) destroy_surface(display, surface);
  terminate(display);
  dlclose(library);
}

}  // namespace

std::string FormatVulkanVersion(std::uint32_t version) {
  const std::uint32_t value = version & 0x3FFFFFFFU;
  const std::uint32_t major = value >> 22U;
  const std::uint32_t minor = (value >> 12U) & 0x3FFU;
  const std::uint32_t patch = value & 0xFFFU;
  return std::to_string(major) + "." + std::to_string(minor) + "." +
         std::to_string(patch);
}

SystemInfo DetectSystemInfo() {
  SystemInfo info;
  struct utsname system = {};
  if (uname(&system) == 0) {
    info.os = OsName(system);
    info.kernel = std::string(system.sysname) + " " + system.release + " (" +
                  system.machine + ")";
    info.architecture = system.machine;
  } else {
    info.os = "Unavailable";
    info.kernel = "Unavailable";
    info.architecture = "Unavailable";
  }
  info.cpu = CpuModel();
  info.cpu_threads = CpuThreads();
  info.memory = TotalMemory();
  DetectGraphics(&info.gpu, &info.gpu_driver);
  std::string vulkan_device;
  DetectVulkan(&info.vulkan_version, &vulkan_device);
  DetectOpenGL(&info.opengl_version, &info.opengl_renderer);
  if (!vulkan_device.empty() &&
      (info.gpu.empty() || info.gpu == "Unavailable" ||
       info.gpu == "unknown")) {
    info.gpu = vulkan_device;
  }
  return info;
}

}  // namespace runtime
}  // namespace mocktail
