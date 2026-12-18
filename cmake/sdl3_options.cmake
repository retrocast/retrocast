# SDL3 build options: static, and only what the frontend uses (video, 2D
# render, audio, gamepads, the file dialog; SDL_INIT_* in core/frontend/sdl3_main.c).
# The display shaders need SDL's GPU API and its GPU renderer (Direct3D 12,
# Vulkan or Metal); without a GPU device the window falls back to the other
# 2D renderers (D3D11 on Windows, OpenGL elsewhere). Vulkan is loaded at run
# time, so building it in needs no library.
# Used by CMakeLists.txt and, as an initial cache (cmake -C), by the release
# workflow's separate SDL3 build (.github/workflows/release.yml).
set(SDL_SHARED OFF CACHE BOOL "" FORCE)
set(SDL_STATIC ON CACHE BOOL "" FORCE)
set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
set(SDL_DIALOG ON CACHE BOOL "" FORCE)  # Open game... (the start screen)
foreach(used GPU RENDER_GPU VULKAN)
    set(SDL_${used} ON CACHE BOOL "" FORCE)
endforeach()
foreach(unused CAMERA HAPTIC POWER SENSOR TRAY RENDER_VULKAN)
    set(SDL_${unused} OFF CACHE BOOL "" FORCE)
endforeach()
