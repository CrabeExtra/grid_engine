#include "../window.hpp"
#include "window_impl.hpp"
#include "xdg-shell-client-protocol.h"

#include <cstring>
#include <vulkan/vulkan.h>
#include <vulkan/vulkan_wayland.h>
#include <wayland-client-protocol.h>
#include <wayland-client.h>
#include <stdexcept>

Window::Window(
    std::function<void()> render, 
    std::optional<std::function<void(float width, float height)>> onResize,
    std::optional<std::function<void(int x, int y)>> onMouseMove,
    std::optional<std::function<void(MouseButton button, int x, int y)>> onMouseDown,
    std::optional<std::function<void(MouseButton button, int x, int y)>> onMouseUp,
    std::optional<std::function<void(Key k)>> onKeyDown,
    std::optional<std::function<void(Key k)>> onKeyUp
) {
    impl = new Impl();
    impl->render = render;
    impl->onResize = *onResize;
    impl->onMouseMove = *onMouseMove;
    impl->onMouseDown = *onMouseDown;
    impl->onMouseUp = *onMouseUp;
    impl->onKeyDown = *onKeyDown;
    impl->onKeyUp = *onKeyUp;
}

void Window::createWindow(const std::string& title) {
    // connect to wayland, request globals.
    impl->display = wl_display_connect(nullptr);
    if(!impl->display){
        throw std::runtime_error("Display found null when connecting to Wayland.");
    }
    wl_registry* registry = wl_display_get_registry(impl->display);
    wl_registry_add_listener(registry, &Impl::kRegistryListener, impl);
    wl_display_roundtrip(impl->display);
    wl_registry_destroy(registry);
    
    if(!impl->compositor || !impl->wmBase) {
        throw std::runtime_error("Error connecting to Wayland.");
    }
    
    impl->surface = nullptr;
    
    // create the window's surface (pixel grid).
    impl->surface = wl_compositor_create_surface(impl->compositor);
    impl->xdgSurface = xdg_wm_base_get_xdg_surface(impl->wmBase, impl->surface);
    impl->toplevel = xdg_surface_get_toplevel(impl->xdgSurface);
    
    // give the window a title.
    xdg_toplevel_set_title(impl->toplevel, title.c_str());
    
    // init surface
    wl_surface_commit(impl->surface);
    wl_display_roundtrip(impl->display);
    
    // create the vulkan instance with wayland surface ext.
    const char* instance_exts[] = {
        VK_KHR_SURFACE_EXTENSION_NAME,
        VK_KHR_WAYLAND_SURFACE_EXTENSION_NAME
    };
    VkApplicationInfo app_info{VK_STRUCTURE_TYPE_APPLICATION_INFO};
    app_info.apiVersion = VK_API_VERSION_1_3;
    
    VkInstanceCreateInfo inst_info{VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO};
    inst_info.pApplicationInfo = &app_info;
    inst_info.enabledExtensionCount = 2;
    inst_info.ppEnabledExtensionNames = instance_exts;
    if (vkCreateInstance(&inst_info, nullptr, &impl->instance) != VK_SUCCESS) throw std::runtime_error("Error during creation of vulkan instance.");
    
    // wrap the wayland surface with Vulkan
    VkWaylandSurfaceCreateInfoKHR surf_info{VK_STRUCTURE_TYPE_WAYLAND_SURFACE_CREATE_INFO_KHR};
    surf_info.display = impl->display;
    surf_info.surface = impl->surface;
    if (vkCreateWaylandSurfaceKHR(impl->instance, &surf_info, nullptr, &impl->vkSurface) != VK_SUCCESS) {
        throw std::runtime_error("Error while wrapping wayland surface with vulkan.");
    }
    
    // pick GPU and queue family supporting graphics.
    // TODO: ensure graphics card is the correct / highest performance GPU. And add a function that allows for this to be switched out so that apps can display 'settings'
    std::uint32_t gpu_count = 0;
    vkEnumeratePhysicalDevices(impl->instance, &gpu_count, nullptr);
    if (gpu_count == 0) throw std::runtime_error("Error, GPU count 0.");;
    std::vector<VkPhysicalDevice> gpus(gpu_count);
    vkEnumeratePhysicalDevices(impl->instance, &gpu_count, gpus.data());

    std::uint32_t queue_family = UINT32_MAX;
    for (VkPhysicalDevice candidate : gpus) {
        std::uint32_t qf_count = 0;
        vkGetPhysicalDeviceQueueFamilyProperties(candidate, &qf_count, nullptr);
        std::vector<VkQueueFamilyProperties> qfs(qf_count);
        vkGetPhysicalDeviceQueueFamilyProperties(candidate, &qf_count, qfs.data());

        for (std::uint32_t i = 0; i < qf_count; ++i) {
            VkBool32 can_present = VK_FALSE;
            vkGetPhysicalDeviceSurfaceSupportKHR(candidate, i, impl->vkSurface, &can_present);
            if ((qfs[i].queueFlags & VK_QUEUE_GRAPHICS_BIT) && can_present) {
                impl->gpu = candidate;
                queue_family = i;
                break;
            }
        }
        if (impl->gpu != VK_NULL_HANDLE) break;
    }
    if (impl->gpu == VK_NULL_HANDLE) throw std::runtime_error("GPU NULL handle.");;

    float priority = 1.0f;
    VkDeviceQueueCreateInfo queue_info{VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO};
    queue_info.queueFamilyIndex = queue_family;
    queue_info.queueCount = 1;
    queue_info.pQueuePriorities = &priority;

    const char* device_exts[] = {VK_KHR_SWAPCHAIN_EXTENSION_NAME};
    VkDeviceCreateInfo dev_info{VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO};
    dev_info.queueCreateInfoCount = 1;
    dev_info.pQueueCreateInfos = &queue_info;
    dev_info.enabledExtensionCount = 1;
    dev_info.ppEnabledExtensionNames = device_exts;
    if (vkCreateDevice(impl->gpu, &dev_info, nullptr, &impl->device) != VK_SUCCESS) throw std::runtime_error("Error while creating GPU device.");;

    vkGetDeviceQueue(impl->device, queue_family, 0, &impl->queue); 
    
    // Create VkSwapChain and fetch presentable images.
    VkSurfaceCapabilitiesKHR caps{};
    vkGetPhysicalDeviceSurfaceCapabilitiesKHR(impl->gpu, impl->vkSurface, &caps);

    std::uint32_t fmt_count = 0;
    vkGetPhysicalDeviceSurfaceFormatsKHR(impl->gpu, impl->vkSurface, &fmt_count, nullptr);
    std::vector<VkSurfaceFormatKHR> formats(fmt_count);
    vkGetPhysicalDeviceSurfaceFormatsKHR(impl->gpu, impl->vkSurface, &fmt_count, formats.data());

    std::uint32_t img_count = caps.minImageCount + 1;
    if (caps.maxImageCount > 0 && img_count > caps.maxImageCount) {
        img_count = caps.maxImageCount;
    }

    VkSwapchainCreateInfoKHR sc_info{VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR};
    sc_info.surface = impl->vkSurface;
    sc_info.minImageCount = img_count;
    sc_info.imageFormat = formats[0].format;
    sc_info.imageColorSpace = formats[0].colorSpace;
    sc_info.imageExtent = (caps.currentExtent.width != UINT32_MAX)
        ? caps.currentExtent
        : VkExtent2D{1000, 480}; // TODO: pass these values from app.
    sc_info.imageArrayLayers = 1;
    sc_info.imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
    sc_info.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
    sc_info.preTransform = caps.currentTransform;
    sc_info.compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
    sc_info.presentMode = VK_PRESENT_MODE_FIFO_KHR;
    sc_info.clipped = VK_TRUE;
    if (vkCreateSwapchainKHR(impl->device, &sc_info, nullptr, &impl->swapchain) != VK_SUCCESS) {
        throw std::runtime_error("Error creating Vulkan swapchain.");;
    }

    std::uint32_t sc_img_count = 0;
    vkGetSwapchainImagesKHR(impl->device, impl->swapchain, &sc_img_count, nullptr);
    impl->swapchainImages.resize(sc_img_count);
    vkGetSwapchainImagesKHR(impl->device, impl->swapchain, &sc_img_count, impl->swapchainImages.data());
}
