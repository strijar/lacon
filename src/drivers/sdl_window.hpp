// LVGL provenance and MIT notice: sdl_window.cpp.
#ifndef LACON_DRIVERS_SDL_WINDOW_HPP
#define LACON_DRIVERS_SDL_WINDOW_HPP

#include "display/display_output.hpp"

struct SDL_Window;
struct SDL_Renderer;
struct SDL_Texture;
union SDL_Event;

namespace lacon {

class SdlEventLoop;

// Optional SDL2 presentation backend, separate from the lacon core target.
// One fixed-size window, main thread. Owns SDL window/renderer/texture and one
// VIDEO subsystem reference. Resource allocation happens in the constructor;
// check valid(), SDL_GetError() describes SDL failures. No buffer ownership.

class SdlWindow : public DisplayOutput {
  public:
    SdlWindow(const char *title, uint32_t width, uint32_t height) noexcept;
    ~SdlWindow() noexcept override;
    SdlWindow(const SdlWindow &) = delete;
    SdlWindow &operator=(const SdlWindow &) = delete;
    SdlWindow(SdlWindow &&) = delete;
    SdlWindow &operator=(SdlWindow &&) = delete;

    bool valid() const noexcept {
        return texture_ != nullptr;
    }

    // This window must outlive Display.
    // Selected target: RGB565 or XRGB8888/straight ARGB8888; explicit buffer origin.
    // Uploads area using buffer stride. First refresh may consist of many strips.
    // Does not present: call present() once AFTER a successful Display::refresh().

    bool flush(const Area &area, const DrawBuffer &buffer, Point buffer_origin = {}) noexcept override;
    bool present() noexcept; // Copies completed texture, without alpha blending.

    bool closed() const noexcept {
        return closed_;
    }

  private:
    friend class SdlEventLoop;
    // Window lifecycle only; the event loop filters window IDs before dispatch.
    void handle_event(const SDL_Event &event) noexcept;

    SDL_Window   *window_ = nullptr;
    SDL_Renderer *renderer_ = nullptr;
    SDL_Texture  *texture_ = nullptr;
    uint32_t      width_;
    uint32_t      height_;
    bool          video_initialized_ = false;
    bool          uploaded_ = false;
    bool          closed_ = false;
};

} // namespace lacon
#endif // LACON_DRIVERS_SDL_WINDOW_HPP
