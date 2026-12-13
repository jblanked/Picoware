/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */

#include "picoware_screen.h"

#include "asset_manager.h"
#include "picoware_session.h"
#include "theme.h"

#include <string>

namespace screen {
namespace {

constexpr uint32_t kPollPeriodMs = 16;
constexpr uint32_t kStatusWidth = 296;

} // namespace

PicowareScreen::PicowareScreen(viewmodel::BaseViewModel& view_model, app::AssetManager& assets)
    : BaseScreen(view_model, assets) {
    init();
}

void PicowareScreen::build_content(lv_obj_t* root) {
    frame_buf_ = lv_draw_buf_create(view::kScreenWidth, view::kScreenHeight, LV_COLOR_FORMAT_RGB565, 0);
    canvas_ = lv_canvas_create(root);
    lv_canvas_set_draw_buf(canvas_, frame_buf_);
    lv_canvas_fill_bg(canvas_, lv_color_black(), LV_OPA_COVER);

    status_label_ = lv_label_create(root);
    lv_label_set_long_mode(status_label_, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(status_label_, kStatusWidth);
    lv_obj_set_style_text_align(status_label_, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_bg_color(status_label_, lv_color_hex(0x101014), 0);
    lv_obj_set_style_bg_opa(status_label_, LV_OPA_70, 0);
    lv_obj_set_style_radius(status_label_, 6, 0);
    lv_obj_set_style_pad_all(status_label_, 10, 0);
    lv_obj_set_style_text_color(status_label_, lv_color_white(), 0);
    auto* font = assets().load_standard_font(12, app::StandardFontWeight::Regular);
    lv_obj_set_style_text_font(status_label_, font ? font : &lv_font_montserrat_12, 0);
    lv_obj_center(status_label_);

    poll_timer_ = lv_timer_create(poll_timer_cb, kPollPeriodMs, this);
}

PicowareScreen::~PicowareScreen() {
    if (poll_timer_) {
        lv_timer_delete(poll_timer_);
        poll_timer_ = nullptr;
    }
    if (canvas_) {
        lv_obj_delete(canvas_);
        canvas_ = nullptr;
    }
    if (frame_buf_) {
        lv_draw_buf_destroy(frame_buf_);
        frame_buf_ = nullptr;
    }
}

void PicowareScreen::poll_timer_cb(lv_timer_t* timer) {
    auto* screen = static_cast<PicowareScreen*>(lv_timer_get_user_data(timer));
    if (!screen) {
        return;
    }
    auto& session = screen->view_model().picoware();
    session.poll();

    if (screen->frame_buf_ && session.take_frame(static_cast<uint8_t*>(screen->frame_buf_->data),
                                                 screen->frame_buf_->header.stride)) {
        lv_obj_invalidate(screen->canvas_);
    }
    screen->refresh_status();
}

void PicowareScreen::refresh_status() {
    const auto state = view_model().picoware().state();
    if (state == platform::PicowareSession::State::Running) {
        lv_obj_add_flag(status_label_, LV_OBJ_FLAG_HIDDEN);
        return;
    }

    const std::string message = view_model().picoware().message();
    lv_label_set_text(status_label_, message.empty() ? "Starting Picoware..." : message.c_str());
    lv_obj_remove_flag(status_label_, LV_OBJ_FLAG_HIDDEN);
}

} // namespace screen
