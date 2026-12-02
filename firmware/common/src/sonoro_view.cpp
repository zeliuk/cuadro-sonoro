#include "sonoro_view.hpp"

#include "qrcodegen.hpp"
#include "src/misc/lv_timer.h"

#include <algorithm>
#include <string>

namespace sonoro {

namespace {
// Capas conservadas para poder reactivarlas; la reproducción muestra solo la imagen.
constexpr bool kShowPlaybackTextOverlays = false;

lv_obj_t* make_label(lv_obj_t* parent, const char* text, const lv_font_t* font,
                     lv_color_t color, int x, int y, int width, int height) {
    auto* label = lv_label_create(parent);
    lv_label_set_text(label, text);
    lv_label_set_long_mode(label, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(label, width);
    lv_obj_set_height(label, height);
    lv_obj_set_style_text_font(label, font, 0);
    lv_obj_set_style_text_color(label, color, 0);
    lv_obj_set_style_text_line_space(label, 2, 0);
    lv_obj_set_pos(label, x, y);
    return label;
}
}

View::View(const lv_image_dsc_t* decorative_image, const lv_image_dsc_t* album_cover,
           const lv_font_t* title_font, const lv_font_t* artist_font)
    : decorative_image_(decorative_image), default_decorative_image_(decorative_image),
      current_cover_(album_cover),
      title_font_(title_font), artist_font_(artist_font) {
    showIdle(true);
}

void View::beginScreen() {
    if (qr_timer_) {
        lv_timer_delete(qr_timer_);
        qr_timer_ = nullptr;
    }

    pending_screen_ = lv_obj_create(nullptr);
    lv_obj_set_style_bg_color(pending_screen_, lv_color_hex(0xeee5da), 0);
    lv_obj_set_style_bg_opa(pending_screen_, LV_OPA_COVER, 0);
    content_ = lv_obj_create(pending_screen_);
    lv_obj_remove_style_all(content_);
    lv_obj_set_size(content_, LV_PCT(100), LV_PCT(100));
    lv_obj_clear_flag(content_, LV_OBJ_FLAG_SCROLLABLE);
    qr_layer_ = nullptr;
    song_overlay_ = nullptr;
    firebase_audio_overlay_ = nullptr;
    firebase_audio_spinner_ = nullptr;
    firebase_audio_label_ = nullptr;
    initial_loading_spinner_ = nullptr;
}

void View::loadScreen() {
    if (!pending_screen_) return;
    lv_screen_load_anim(pending_screen_, LV_SCREEN_LOAD_ANIM_NONE, 0, 0, true);
    pending_screen_ = nullptr;
    content_ = nullptr;
}

lv_obj_t* View::addQr(lv_obj_t* parent, const std::string& payload, int max_size, int x, int y,
                      bool center_horizontally, int* actual_size_out) {
    const auto qr = qrcodegen::QrCode::encodeText(payload.c_str(), qrcodegen::QrCode::Ecc::MEDIUM);
    const int modules = qr.getSize();
    constexpr int quiet_zone = 4;
    const int cell_size = std::max(1, std::min(8, max_size / (modules + quiet_zone * 2)));
    const int actual_size = cell_size * (modules + quiet_zone * 2);
    qr_pixels_.assign(static_cast<size_t>(actual_size) * actual_size * 3, 255);
    for (int row = 0; row < modules; ++row) {
        for (int col = 0; col < modules; ++col) {
            if (!qr.getModule(col, row)) continue;
            const int left = (col + quiet_zone) * cell_size;
            const int top = (row + quiet_zone) * cell_size;
            for (int py = top; py < top + cell_size; ++py) {
                for (int px = left; px < left + cell_size; ++px) {
                    const size_t index = (static_cast<size_t>(py) * actual_size + px) * 3;
                    qr_pixels_[index] = qr_pixels_[index + 1] = qr_pixels_[index + 2] = 23;
                }
            }
        }
    }
    qr_image_.header.magic = LV_IMAGE_HEADER_MAGIC;
    qr_image_.header.cf = LV_COLOR_FORMAT_RGB888;
    qr_image_.header.w = actual_size;
    qr_image_.header.h = actual_size;
    qr_image_.header.stride = actual_size * 3;
    qr_image_.data_size = qr_pixels_.size();
    qr_image_.data = qr_pixels_.data();
    auto* image = lv_image_create(parent);
    lv_image_set_src(image, &qr_image_);
    lv_obj_set_pos(image, center_horizontally ? (480 - actual_size) / 2 : x, y);
    if (actual_size_out) *actual_size_out = actual_size;
    return image;
}

void View::showIdle(bool initial_data_loading) {
    playing_ = false;
    mode_ = Mode::Idle;
    beginScreen();
    auto* image = lv_image_create(content_);
    lv_image_set_src(image, decorative_image_);
    lv_obj_set_size(image, 480, 480);
    lv_image_set_scale(image, 256);
    lv_obj_center(image);
    setInitialDataLoading(initial_data_loading);
    loadScreen();
}

void View::setDecorativeImage(const lv_image_dsc_t* image) {
    const bool refresh_idle = mode_ == Mode::Idle;
    const bool keep_loading = initial_loading_spinner_ != nullptr;
    decorative_image_ = image ? image : default_decorative_image_;
    if (refresh_idle) showIdle(keep_loading);
}

void View::setInitialDataLoading(bool loading) {
    if (mode_ != Mode::Idle) return;
    if (!loading) {
        if (initial_loading_spinner_) lv_obj_delete(initial_loading_spinner_);
        initial_loading_spinner_ = nullptr;
        return;
    }
    if (initial_loading_spinner_ || !content_) return;
    initial_loading_spinner_ = lv_spinner_create(content_);
    lv_spinner_set_anim_params(initial_loading_spinner_, 900, 270);
    lv_obj_set_size(initial_loading_spinner_, 32, 32);
    lv_obj_set_style_arc_width(initial_loading_spinner_, 3, LV_PART_MAIN);
    lv_obj_set_style_arc_color(initial_loading_spinner_, lv_color_hex(0xd8cbbb), LV_PART_MAIN);
    lv_obj_set_style_arc_width(initial_loading_spinner_, 3, LV_PART_INDICATOR);
    lv_obj_set_style_arc_color(initial_loading_spinner_, lv_color_hex(0xc77c42), LV_PART_INDICATOR);
    lv_obj_align(initial_loading_spinner_, LV_ALIGN_BOTTOM_RIGHT, -22, -22);
}

void View::showDiagnostic(const std::string& version) {
    playing_ = false;
    mode_ = Mode::Diagnostic;
    beginScreen();
    auto* name = make_label(content_, "Sonoro", title_font_, lv_color_hex(0x272824),
                            32, 176, 416, 56);
    lv_obj_set_style_text_align(name, LV_TEXT_ALIGN_CENTER, 0);
    auto* label = make_label(content_, "DIAGNÓSTICO DE FIRMWARE", artist_font_,
                             lv_color_hex(0x777164), 32, 238, 416, 36);
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, 0);
    auto* version_label = make_label(content_, version.c_str(), artist_font_,
                                     lv_color_hex(0x777164), 32, 282, 416, 32);
    lv_obj_set_style_text_align(version_label, LV_TEXT_ALIGN_CENTER, 0);
    auto* controls = make_label(content_, "BOOT: hueco 1 (mantén 2 s para QR)\nPWR: hueco 2",
                                artist_font_, lv_color_hex(0x777164), 24, 334, 432, 56);
    lv_obj_set_style_text_align(controls, LV_TEXT_ALIGN_CENTER, 0);
    loadScreen();
}

void View::showSong(const lv_image_dsc_t* cover, const std::string& title, const std::string& artist) {
    playing_ = true;
    mode_ = Mode::Song;
    current_cover_ = cover;
    title_ = title;
    artist_ = artist;
    beginScreen();
    auto* image = lv_image_create(content_);
    lv_image_set_src(image, cover);
    lv_image_set_scale(image, 384);
    lv_obj_center(image);

    if constexpr (kShowPlaybackTextOverlays) {
        song_overlay_ = lv_obj_create(content_);
        lv_obj_remove_style_all(song_overlay_);
        lv_obj_set_size(song_overlay_, 480, 144);
        lv_obj_align(song_overlay_, LV_ALIGN_BOTTOM_MID, 0, 0);
        lv_obj_set_style_bg_color(song_overlay_, lv_color_hex(0x151613), 0);
        lv_obj_set_style_bg_opa(song_overlay_, LV_OPA_90, 0);
        lv_obj_set_style_pad_all(song_overlay_, 0, 0);

        auto* title_label = make_label(song_overlay_, title.c_str(), title_font_,
                                       lv_color_hex(0xfff8ed), 24, 16, 432, 66);
        lv_obj_set_style_text_letter_space(title_label, 0, 0);
        make_label(song_overlay_, artist.c_str(), artist_font_,
                   lv_color_hex(0xe9b980), 24, 92, 432, 30);
    }
    loadScreen();
}

void View::showQr(bool return_after_timeout) {
    qr_return_mode_ = mode_;
    beginScreen();
    mode_ = Mode::Qr;
    qr_layer_ = lv_obj_create(content_);
    lv_obj_remove_style_all(qr_layer_);
    lv_obj_set_size(qr_layer_, 480, 480);
    lv_obj_set_style_bg_color(qr_layer_, lv_color_hex(0xeee5da), 0);
    lv_obj_set_style_bg_opa(qr_layer_, LV_OPA_COVER, 0);

    int actual_size = 0;
    auto* qr_image = addQr(qr_layer_, qr_url_, 360, 0, 0, true, &actual_size);
    constexpr int instruction_gap = 16;
    constexpr int instruction_height = 32;
    const int block_height = actual_size + instruction_gap + instruction_height;
    const int start_y = (480 - block_height) / 2;
    lv_obj_set_y(qr_image, start_y);
    auto* instruction = make_label(qr_layer_, "Escanea para elegir tu música", title_font_,
                                   lv_color_hex(0x272824), 24,
                                   start_y + actual_size + instruction_gap, 432,
                                   instruction_height);
    lv_obj_set_style_text_align(instruction, LV_TEXT_ALIGN_CENTER, 0);
    loadScreen();
    if (return_after_timeout) {
        qr_timer_ = lv_timer_create([](lv_timer_t* timer) {
            auto* self = static_cast<View*>(lv_timer_get_user_data(timer));
            self->qr_timer_ = nullptr;
            lv_timer_delete(timer);
            switch (self->qr_return_mode_) {
                case Mode::FirebaseCover:
                    self->showFirebaseCover(self->firebase_identifier_, self->firebase_slot_,
                                            self->firebase_title_, self->firebase_artist_,
                                            self->firebase_cover_);
                    break;
                case Mode::FirebaseAudioLoading:
                    self->showFirebaseCover(self->firebase_identifier_, self->firebase_slot_,
                                            self->firebase_title_, self->firebase_artist_,
                                            self->firebase_cover_, true);
                    break;
                case Mode::FirebaseAudioError: {
                    const std::string status = self->firebase_audio_status_;
                    self->showFirebaseCover(self->firebase_identifier_, self->firebase_slot_,
                                            self->firebase_title_, self->firebase_artist_,
                                            self->firebase_cover_, false, status);
                    break;
                }
                case Mode::FirebaseLoading:
                    self->showFirebaseLoading(self->firebase_slot_);
                    break;
                case Mode::Diagnostic:
                    if (!self->firebase_identifier_.empty()) {
                        self->showFirebaseStatus(self->firebase_identifier_, self->firebase_status_,
                                                 self->firebase_connected_);
                    } else {
                        self->refresh();
                    }
                    break;
                default:
                    self->refresh();
                    break;
            }
        }, 20000, this);
    }
}

void View::showWifiSetup(const std::string& ssid, const std::string& password,
                         const std::string& status) {
    mode_ = Mode::Diagnostic;
    beginScreen();
    auto* title = make_label(content_, "Conecta tu cuadro a Wi-Fi", title_font_,
                             lv_color_hex(0x272824), 24, 28, 432, 40);
    lv_obj_set_style_text_align(title, LV_TEXT_ALIGN_CENTER, 0);
    const std::string wifi_qr = "WIFI:T:WPA;S:" + ssid + ";P:" + password + ";;";
    addQr(content_, wifi_qr, 214, 28, 102);

    make_label(content_, "Red temporal", artist_font_, lv_color_hex(0x777164),
               258, 150, 202, 22);
    make_label(content_, ssid.c_str(), title_font_, lv_color_hex(0x272824),
               258, 174, 202, 30);
    make_label(content_, "Clave temporal", artist_font_, lv_color_hex(0x777164),
               258, 210, 202, 22);
    make_label(content_, password.c_str(), title_font_, lv_color_hex(0x272824),
               258, 234, 202, 30);
    auto* instruction = make_label(
        content_, "Escanea el QR y abre http://192.168.4.1 en el móvil;\nsi avisa que no hay Internet, permanece conectado a esta red.",
        artist_font_, lv_color_hex(0x272824), 24, 344, 432, 64);
    lv_obj_set_style_text_align(instruction, LV_TEXT_ALIGN_CENTER, 0);
    if (!status.empty()) {
        make_label(content_, status.c_str(), artist_font_, lv_color_hex(0x9b4d32),
                   24, 432, 432, 36);
    }
    loadScreen();
}

void View::showWifiConnecting(const std::string& ssid) {
    mode_ = Mode::Diagnostic;
    beginScreen();
    auto* title = make_label(content_, "Conectando a Wi-Fi", title_font_,
                             lv_color_hex(0x272824), 24, 170, 432, 44);
    lv_obj_set_style_text_align(title, LV_TEXT_ALIGN_CENTER, 0);
    auto* detail = make_label(content_, ssid.c_str(), artist_font_,
                              lv_color_hex(0x777164), 24, 224, 432, 40);
    lv_obj_set_style_text_align(detail, LV_TEXT_ALIGN_CENTER, 0);
    loadScreen();
}

void View::showFirebaseStatus(const std::string& identifier, const std::string& status,
                              bool connected) {
    firebase_identifier_ = identifier;
    firebase_status_ = status;
    firebase_connected_ = connected;
    firebase_slot_ = -1;
    firebase_cover_ = nullptr;
    mode_ = Mode::Diagnostic;
    beginScreen();
    auto* title = make_label(content_, connected ? "Conectado a Firebase" : "Firebase no disponible",
                             title_font_, connected ? lv_color_hex(0x466a47) : lv_color_hex(0x9b4d32),
                             24, 138, 432, 44);
    lv_obj_set_style_text_align(title, LV_TEXT_ALIGN_CENTER, 0);
    const std::string id = "Identificador de prueba: " + identifier;
    auto* id_label = make_label(content_, id.c_str(), artist_font_, lv_color_hex(0x777164),
                                24, 196, 432, 32);
    lv_obj_set_style_text_align(id_label, LV_TEXT_ALIGN_CENTER, 0);
    auto* detail = make_label(content_, status.c_str(), artist_font_, lv_color_hex(0x272824),
                              36, 250, 408, 100);
    lv_obj_set_style_text_align(detail, LV_TEXT_ALIGN_CENTER, 0);
    loadScreen();
}

void View::showFirebaseLoading(int slot_number, const std::string& identifier) {
    if (!identifier.empty()) firebase_identifier_ = identifier;
    firebase_slot_ = slot_number;
    firebase_cover_ = nullptr;
    mode_ = Mode::FirebaseLoading;
    beginScreen();
    auto* title = make_label(content_, "Cargando selección", title_font_,
                             lv_color_hex(0x272824), 24, 150, 432, 48);
    lv_obj_set_style_text_align(title, LV_TEXT_ALIGN_CENTER, 0);
    auto* spinner = lv_spinner_create(content_);
    lv_spinner_set_anim_params(spinner, 900, 270);
    lv_obj_set_size(spinner, 76, 76);
    lv_obj_set_style_arc_width(spinner, 8, LV_PART_MAIN);
    lv_obj_set_style_arc_color(spinner, lv_color_hex(0xd8cbbb), LV_PART_MAIN);
    lv_obj_set_style_arc_width(spinner, 8, LV_PART_INDICATOR);
    lv_obj_set_style_arc_color(spinner, lv_color_hex(0xc77c42), LV_PART_INDICATOR);
    lv_obj_align(spinner, LV_ALIGN_CENTER, 0, 8);
    const std::string detail = "Hueco " + std::to_string(slot_number);
    auto* label = make_label(content_, detail.c_str(), artist_font_,
                              lv_color_hex(0x777164), 24, 284, 432, 32);
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, 0);
    loadScreen();
}

void View::showFirebaseCover(const std::string& identifier, int slot_number, const std::string& title,
                             const std::string& artist, const lv_image_dsc_t* cover,
                             bool audio_loading, const std::string& audio_status) {
    if (!cover || !cover->data || cover->header.w == 0 || cover->header.h == 0) return;
    firebase_identifier_ = identifier;
    firebase_slot_ = slot_number;
    firebase_title_ = title;
    firebase_artist_ = artist;
    firebase_cover_ = cover;
    firebase_audio_status_ = audio_status;
    mode_ = !audio_status.empty() ? Mode::FirebaseAudioError :
            audio_loading ? Mode::FirebaseAudioLoading : Mode::FirebaseCover;
    beginScreen();
    auto* image = lv_image_create(content_);
    lv_image_set_src(image, cover);
    const int largest_dimension = std::max(cover->header.w, cover->header.h);
    const uint32_t scale = static_cast<uint32_t>((480U * 256U) / largest_dimension);
    lv_image_set_scale(image, scale);
    lv_obj_center(image);

    if constexpr (kShowPlaybackTextOverlays) {
        auto* badge = lv_obj_create(content_);
        lv_obj_remove_style_all(badge);
        lv_obj_set_size(badge, 480, 44);
        lv_obj_align(badge, LV_ALIGN_TOP_MID, 0, 0);
        lv_obj_set_style_bg_color(badge, lv_color_hex(0x151613), 0);
        lv_obj_set_style_bg_opa(badge, LV_OPA_80, 0);
        const std::string badge_text = "Prueba · hueco " + std::to_string(slot_number) + " · " + identifier;
        make_label(badge, badge_text.c_str(), artist_font_,
                   lv_color_hex(0xfff8ed), 18, 10, 444, 26);

        auto* overlay = lv_obj_create(content_);
        lv_obj_remove_style_all(overlay);
        lv_obj_set_size(overlay, 480, 144);
        lv_obj_align(overlay, LV_ALIGN_BOTTOM_MID, 0, 0);
        lv_obj_set_style_bg_color(overlay, lv_color_hex(0x151613), 0);
        lv_obj_set_style_bg_opa(overlay, LV_OPA_90, 0);
        lv_obj_set_style_pad_all(overlay, 0, 0);
        make_label(overlay, title.c_str(), title_font_, lv_color_hex(0xfff8ed),
                   24, 16, 432, 66);
        make_label(overlay, artist.c_str(), artist_font_, lv_color_hex(0xe9b980),
                   24, 92, 432, 30);
    }
    if (audio_loading || !audio_status.empty()) createFirebaseAudioOverlay(audio_loading, audio_status);
    loadScreen();
}

void View::createFirebaseAudioOverlay(bool loading, const std::string& status) {
    if (loading) {
        firebase_audio_overlay_ = lv_obj_create(content_);
        lv_obj_remove_style_all(firebase_audio_overlay_);
        lv_obj_set_size(firebase_audio_overlay_, 32, 32);
        lv_obj_align(firebase_audio_overlay_, LV_ALIGN_BOTTOM_RIGHT, -22, -22);
        firebase_audio_spinner_ = lv_spinner_create(firebase_audio_overlay_);
        lv_spinner_set_anim_params(firebase_audio_spinner_, 900, 270);
        lv_obj_set_size(firebase_audio_spinner_, 32, 32);
        lv_obj_set_style_arc_width(firebase_audio_spinner_, 3, LV_PART_MAIN);
        lv_obj_set_style_arc_color(firebase_audio_spinner_, lv_color_hex(0xd8cbbb), LV_PART_MAIN);
        lv_obj_set_style_arc_width(firebase_audio_spinner_, 3, LV_PART_INDICATOR);
        lv_obj_set_style_arc_color(firebase_audio_spinner_, lv_color_hex(0xc77c42), LV_PART_INDICATOR);
        lv_obj_center(firebase_audio_spinner_);
        return;
    }

    firebase_audio_overlay_ = lv_obj_create(content_);
    lv_obj_remove_style_all(firebase_audio_overlay_);
    lv_obj_set_size(firebase_audio_overlay_, 360, 48);
    lv_obj_align(firebase_audio_overlay_, LV_ALIGN_TOP_MID, 0, 54);
    lv_obj_set_style_bg_color(firebase_audio_overlay_, lv_color_hex(0x763d2b), 0);
    lv_obj_set_style_bg_opa(firebase_audio_overlay_, LV_OPA_90, 0);
    lv_obj_set_style_radius(firebase_audio_overlay_, 12, 0);

    int label_x = 14;
    const int label_width = 332;
    firebase_audio_label_ = make_label(firebase_audio_overlay_, status.c_str(), artist_font_,
        lv_color_hex(0xfff8ed), label_x, 9, label_width, 30);
    lv_obj_set_style_text_align(firebase_audio_label_, LV_TEXT_ALIGN_CENTER, 0);
}

void View::setFirebaseAudioLoading(bool loading, const std::string& error) {
    Mode state = mode_ == Mode::Qr ? qr_return_mode_ : mode_;
    if (state == Mode::FirebaseLoading) {
        if (loading) return;
        const std::string status = error.empty()
            ? "Reproduciendo audio del hueco " + std::to_string(firebase_slot_) + "."
            : error;
        if (mode_ == Mode::Qr) {
            firebase_status_ = status;
            firebase_connected_ = true;
            qr_return_mode_ = Mode::Diagnostic;
        } else {
            showFirebaseStatus(firebase_identifier_, status, true);
        }
        return;
    }
    if (state != Mode::FirebaseCover && state != Mode::FirebaseAudioLoading &&
        state != Mode::FirebaseAudioError) return;

    firebase_audio_status_ = error;
    if (mode_ == Mode::Qr) {
        qr_return_mode_ = !error.empty() ? Mode::FirebaseAudioError :
                          loading ? Mode::FirebaseAudioLoading : Mode::FirebaseCover;
        return;
    }

    mode_ = !error.empty() ? Mode::FirebaseAudioError :
            loading ? Mode::FirebaseAudioLoading : Mode::FirebaseCover;
    if (!loading && error.empty()) {
        if (firebase_audio_overlay_) lv_obj_delete(firebase_audio_overlay_);
        firebase_audio_overlay_ = nullptr;
        firebase_audio_spinner_ = nullptr;
        firebase_audio_label_ = nullptr;
        mode_ = Mode::FirebaseCover;
        return;
    }

    if (!error.empty()) {
        if (firebase_audio_overlay_) lv_obj_delete(firebase_audio_overlay_);
        firebase_audio_overlay_ = nullptr;
        firebase_audio_spinner_ = nullptr;
        firebase_audio_label_ = nullptr;
        createFirebaseAudioOverlay(false, error);
    } else if (!firebase_audio_overlay_) {
        createFirebaseAudioOverlay(loading, error);
    }
    mode_ = !error.empty() ? Mode::FirebaseAudioError :
            loading ? Mode::FirebaseAudioLoading : Mode::FirebaseCover;
}

void View::refresh() {
    if (playing_) showSong(current_cover_, title_, artist_);
    else showIdle();
}

}
