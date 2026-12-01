#pragma once

#include "lvgl.h"

#include <string>
#include <vector>

extern "C" {
LV_FONT_DECLARE(sonoro_noto_sans_20);
LV_FONT_DECLARE(sonoro_noto_sans_16);
}

namespace sonoro {

class View {
public:
    enum class Mode { Diagnostic, Idle, Song, FirebaseLoading, FirebaseCover,
                      FirebaseAudioLoading, FirebaseAudioError, Qr };
    View(const lv_image_dsc_t* decorative_image, const lv_image_dsc_t* album_cover,
         const lv_font_t* title_font, const lv_font_t* artist_font);
    void showSong(const lv_image_dsc_t* cover, const std::string& title, const std::string& artist);
    void setQrUrl(const std::string& url) { qr_url_ = url; }
    void showIdle(bool initial_data_loading = false);
    void setDecorativeImage(const lv_image_dsc_t* image);
    void setInitialDataLoading(bool loading);
    void showDiagnostic(const std::string& version);
    void showQr(bool return_after_timeout = true);
    void showWifiSetup(const std::string& ssid, const std::string& password,
                       const std::string& status = "");
    void showWifiConnecting(const std::string& ssid);
    void showFirebaseStatus(const std::string& identifier, const std::string& status,
                           bool connected);
    void showFirebaseLoading(int slot_number, const std::string& identifier = "");
    void showFirebaseCover(const std::string& identifier, int slot_number, const std::string& title,
                           const std::string& artist, const lv_image_dsc_t* cover,
                           bool audio_loading = false, const std::string& audio_status = "");
    void setFirebaseAudioLoading(bool loading, const std::string& error = "");
    void refresh();
    Mode mode() const { return mode_; }

private:
    void beginScreen();
    void loadScreen();
    void createFirebaseAudioOverlay(bool loading, const std::string& status);
    lv_obj_t* addQr(lv_obj_t* parent, const std::string& payload, int max_size, int x, int y,
                    bool center_horizontally = false, int* actual_size = nullptr);
    lv_obj_t* pending_screen_ = nullptr;
    lv_obj_t* content_ = nullptr;
    lv_obj_t* qr_layer_ = nullptr;
    lv_obj_t* song_overlay_ = nullptr;
    lv_obj_t* firebase_audio_overlay_ = nullptr;
    lv_obj_t* firebase_audio_spinner_ = nullptr;
    lv_obj_t* firebase_audio_label_ = nullptr;
    lv_obj_t* initial_loading_spinner_ = nullptr;
    const lv_image_dsc_t* decorative_image_;
    const lv_image_dsc_t* default_decorative_image_;
    const lv_image_dsc_t* current_cover_;
    const lv_font_t* title_font_;
    const lv_font_t* artist_font_;
    bool playing_ = false;
    Mode mode_ = Mode::Idle;
    Mode qr_return_mode_ = Mode::Idle;
    std::string firebase_identifier_;
    std::string firebase_status_;
    std::string firebase_title_;
    std::string firebase_artist_;
    int firebase_slot_ = -1;
    const lv_image_dsc_t* firebase_cover_ = nullptr;
    std::string firebase_audio_status_;
    bool firebase_connected_ = false;
    std::string title_ = "La canción que todavía recuerda el jardín después de la lluvia";
    std::string artist_ = "Artista de prueba · Edición de otoño";
    std::string qr_url_ = "https://sonoro.zeliuk.xyz/#token=cuadro-demo";
    lv_timer_t* qr_timer_ = nullptr;
    std::vector<uint8_t> qr_pixels_;
    lv_image_dsc_t qr_image_{};
};

}
