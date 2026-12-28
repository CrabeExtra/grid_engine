
#include "../window.hpp"
#include "app.hpp"

#include <cstring>
#include <queue>
#include <vulkan/vulkan.h>
#include <wayland-client.h>
#include "./xdg-shell-client-protocol.h"

struct MouseEvent {
    int x;
    int y;
};


struct Window::Impl {
    // wayland vars
    wl_display* display = nullptr;
    wl_surface* surface = nullptr;
    wl_compositor* compositor = nullptr;
    xdg_wm_base* wmBase = nullptr;
    xdg_surface* xdgSurface = nullptr;
    xdg_toplevel* toplevel = nullptr;
    
    // vulkan vars
    VkInstance instance = VK_NULL_HANDLE;
    VkSurfaceKHR vkSurface = VK_NULL_HANDLE;
    VkPhysicalDevice gpu = VK_NULL_HANDLE;
    VkDevice device = VK_NULL_HANDLE;
    VkQueue queue = VK_NULL_HANDLE;
    VkSwapchainKHR swapchain = VK_NULL_HANDLE;
    std::vector<VkImage> swapchainImages;
    
    // injected functions
    std::function<void()> render = nullptr;
    std::function<void(float width, float height)> onResize;
    std::function<void(int x, int y)> onMouseMove;
    std::function<void(MouseButton button, int x, int y)> onMouseDown;
    std::function<void(MouseButton button, int x, int y)> onMouseUp;
    std::function<void(Key k)> onKeyDown;
    std::function<void(Key k)> onKeyUp;
    int height;
    int width;
    std::queue<MouseEvent> clickQueue;
    
    
    static void onRegistryGlobal(
        void* data,
        wl_registry* registry,
        std::uint32_t name,
        const char* interface,
        std::uint32_t version
    ) {
        auto* self = static_cast<Impl*>(data);

        if (std::strcmp(interface, wl_compositor_interface.name) == 0) {
            self->compositor = static_cast<wl_compositor*>(
                wl_registry_bind(registry, name, &wl_compositor_interface, std::min(version, 4u))
            );
        } else if (std::strcmp(interface, xdg_wm_base_interface.name) == 0) {
            self->wmBase = static_cast<xdg_wm_base*>(
                wl_registry_bind(registry, name, &xdg_wm_base_interface, std::min(version, 2u))
            );
        }
    }

    static void onRegistryGlobalRemove(void*, wl_registry*, std::uint32_t) {}

    static constexpr wl_registry_listener kRegistryListener = {
        .global = onRegistryGlobal,
        .global_remove = onRegistryGlobalRemove,
    };
};