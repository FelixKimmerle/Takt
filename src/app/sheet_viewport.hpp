#pragma once

#include "editor_state.hpp"
#include "font.hpp"
#include "layout.hpp"
#include "panels.hpp"
#include "synth.hpp"
#include "theme.hpp"

#include <SDL3/SDL.h>

#include <vector>

namespace takt::ui
{

struct PageTexture
{
    SDL_Texture* tex = nullptr;
    uint32_t px_w = 0;
    uint32_t px_h = 0;
    float pt_w = 0.0f;
    float pt_h = 0.0f;
};

class PageTextureCache
{
  public:
    PageTextureCache() = default;
    ~PageTextureCache();
    PageTextureCache(const PageTextureCache&) = delete;
    PageTextureCache& operator=(const PageTextureCache&) = delete;

    void clear();
    void rebuild(SDL_Renderer* renderer, const SheetLayout& layout, const FontBundle& fonts, float render_dpi);

    const std::vector<PageTexture>& pages() const
    {
        return pages_;
    }

  private:
    std::vector<PageTexture> pages_;
};

// Processes global sheet-editing and playback keyboard shortcuts when no text box is focused.
void handle_global_shortcuts(EditorState& ed, Synthesizer& synth, double now_sec, UiActionRequests& actions);

// Renders the scrollable, zoomable main sheet viewport with selection, playhead,
// vertical pitch dragging, hover ghost notes, and right-click context menu.
void draw_sheet_viewport(EditorState& ed, Synthesizer& synth, const SheetLayout& layout, const PageTextureCache& cache,
                         const UiPalette& pal);

} // namespace takt::ui
