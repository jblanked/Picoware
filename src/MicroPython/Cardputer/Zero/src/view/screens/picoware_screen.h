/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */

#pragma once

#include "base_screen.h"

namespace app {
class AssetManager;
}

namespace screen {

// Shows live Picoware frames with a status overlay.
class PicowareScreen : public BaseScreen {
public:
    PicowareScreen(viewmodel::BaseViewModel& view_model, app::AssetManager& assets);
    ~PicowareScreen() override;

    PicowareScreen(const PicowareScreen&) = delete;
    PicowareScreen& operator=(const PicowareScreen&) = delete;

protected:
    void build_content(lv_obj_t* root) override;

private:
    static void poll_timer_cb(lv_timer_t* timer);
    void refresh_status();

    lv_obj_t* canvas_{nullptr};
    lv_obj_t* status_label_{nullptr};
    lv_draw_buf_t* frame_buf_{nullptr};
    lv_timer_t* poll_timer_{nullptr};
};

} // namespace screen
