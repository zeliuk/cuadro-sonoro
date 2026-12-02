#include "network_manager.hpp"

#include "bsp/esp-bsp.h"
#include "bsp/esp32_s3_touch_lcd_4b.h"
#include "sdkconfig.h"
#include "sonoro_view.hpp"
#include "audio_player.hpp"

#include "cJSON.h"
#include "esp_crt_bundle.h"
#include "esp_event.h"
#include "esp_heap_caps.h"
#include "esp_http_client.h"
#include "esp_http_server.h"
#include "esp_io_expander.h"
#include "esp_log.h"
#include "esp_mac.h"
#include "esp_netif.h"
#include "esp_random.h"
#include "esp_system.h"
#include "esp_wifi.h"
#include "driver/gpio.h"
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"
#include "freertos/task.h"
#include "lwip/inet.h"
#include "lwip/netdb.h"
#include "lwip/sockets.h"
#include "mbedtls/sha256.h"
#include "jpeg_decoder.h"
#include "stb_image.h"
#include "nvs.h"
#include "nvs_flash.h"

#include <array>
#include <climits>
#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstring>
#include <strings.h>
#include <sys/time.h>
#include <unistd.h>
#include <string>
#include <vector>

namespace {
constexpr char TAG[] = "sonoro_network";
constexpr char NVS_NAMESPACE[] = "sonoro";
constexpr char NVS_WIFI_SSID[] = "wifi_ssid";
constexpr char NVS_WIFI_PASS[] = "wifi_pass";
constexpr char NVS_AP_PASS[] = "setup_pass";
constexpr EventBits_t WIFI_READY = BIT0;
constexpr EventBits_t PORTAL_STOP = BIT1;
constexpr EventBits_t AUDIO_REQUEST = BIT3;
constexpr EventBits_t SLOTS_READY = BIT4;
constexpr EventBits_t RENDER_HEALTH_PING = BIT5;
constexpr uint32_t PWR_BUTTON_PIN = IO_EXPANDER_PIN_NUM_4;
constexpr TickType_t BOOT_QR_HOLD_TIME = pdMS_TO_TICKS(2000);
constexpr TickType_t WIFI_RESET_HOLD_TIME = pdMS_TO_TICKS(5000);
constexpr size_t HTTP_BODY_LIMIT = 2048;
constexpr size_t RTDB_BODY_LIMIT = 24576;
constexpr size_t COVER_BODY_LIMIT = 512 * 1024;
constexpr size_t RADIO_IMAGE_BODY_LIMIT = 256 * 1024;
constexpr char PORTAL_HTML[] = R"html(<!doctype html>
<html lang="es"><meta name="viewport" content="width=device-width,initial-scale=1">
<meta charset="utf-8"><title>Configurar Sonoro</title>
<style>body{font:17px system-ui;max-width:34rem;margin:2rem auto;padding:0 1rem;background:#f5efe7;color:#272824}h1{font-size:1.6rem}label{display:block;margin:1rem 0 .35rem}select,input,button{box-sizing:border-box;width:100%;padding:.8rem;border:1px solid #aaa;border-radius:.5rem;font:inherit}button{margin-top:1rem;background:#3c4938;color:white;border:0}p{line-height:1.5}</style>
<h1>Conecta tu cuadro</h1><p>Elige una red doméstica de 2,4 GHz y escribe su contraseña. Se enviará directamente al cuadro y no se compartirá con Firebase.</p>
<button id="refresh" type="button">Buscar redes</button><form id="form"><label for="ssid">Red Wi-Fi</label><select id="ssid" required></select><label for="password">Contraseña de la red</label><input id="password" type="password" autocomplete="current-password"><button>Conectar cuadro</button></form><p id="message" role="status"></p>
<script>const s=document.querySelector('#ssid'),m=document.querySelector('#message');async function scan(){m.textContent='Buscando redes…';try{const r=await fetch('/networks');if(!r.ok)throw 0;const a=await r.json();s.replaceChildren(...a.map(n=>{const o=document.createElement('option');o.value=n.ssid;o.textContent=n.ssid+(n.rssi?' ('+n.rssi+' dBm)':'');return o}));m.textContent=a.length?'Elige tu red.':'No se encontraron redes.'}catch{m.textContent='No se pudo buscar redes. Inténtalo otra vez.'}}document.querySelector('#refresh').onclick=scan;document.querySelector('#form').onsubmit=async e=>{e.preventDefault();m.textContent='Conectando…';try{const r=await fetch('/connect',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({ssid:s.value,password:document.querySelector('#password').value})});m.textContent=r.ok?'El cuadro está intentando conectarse. Mira su pantalla.':'No se pudo iniciar la conexión.'}catch{m.textContent='Se perdió la conexión con el portal. Mira la pantalla del cuadro.'}};scan();</script></html>)html";

struct CoverSelection {
    std::string kind;
    std::string image_key;
    std::string audio_key;
    std::string radio_url;
    std::string radio_image_url;
    std::string radio_codec;
    std::string title;
    std::string artist;
};

struct CoverCache {
    std::string key;
    uint8_t* pixels = nullptr;
    lv_image_dsc_t image{};
};

struct AudioCache {
    std::string key;
    uint8_t* data = nullptr;
    size_t size = 0;
};

sonoro::View* g_view = nullptr;
esp_netif_t* g_ap_netif = nullptr;
httpd_handle_t g_http_server = nullptr;
EventGroupHandle_t g_events = nullptr;
TaskHandle_t g_dns_task = nullptr;
bool g_provisioning = false;
bool g_has_saved_wifi = false;
std::atomic<bool> g_cover_screen_visible{false};
int g_disconnect_count = 0;
std::array<char, 33> g_ssid{};
std::array<char, 65> g_password{};
std::array<char, 33> g_candidate_ssid{};
std::array<char, 65> g_candidate_password{};
std::array<char, 33> g_ap_ssid{};
std::array<char, 17> g_ap_password{};
std::string g_rtdb_status;
std::array<CoverCache, 3> g_cover_cache{};
CoverCache g_home_image_cache{};
std::array<AudioCache, 3> g_audio_cache{};
SemaphoreHandle_t g_audio_cache_mutex = nullptr;
std::array<CoverSelection, 3> g_slots{};
SemaphoreHandle_t g_slots_mutex = nullptr;
SemaphoreHandle_t g_network_mutex = nullptr;
std::atomic<int> g_selected_slot{-1};
std::atomic<int> g_audio_requested_slot{-1};
std::atomic<uint32_t> g_audio_request_generation{0};
std::atomic<int> g_displayed_slot{-1};
std::atomic<int> g_view_ready_slot{-1};
std::atomic<uint32_t> g_last_render_health_ping_ms{0};

class NetworkGuard {
public:
    explicit NetworkGuard(TickType_t timeout = portMAX_DELAY) : locked_(g_network_mutex &&
        xSemaphoreTake(g_network_mutex, timeout) == pdTRUE) {}
    ~NetworkGuard() { if (locked_) xSemaphoreGive(g_network_mutex); }
    explicit operator bool() const { return locked_; }
private:
    bool locked_;
};

void show_wifi_setup(const std::string& status = {}) {
    if (!g_view || !bsp_display_lock(pdMS_TO_TICKS(500))) return;
    g_view->showWifiSetup(g_ap_ssid.data(), g_ap_password.data(), status);
    bsp_display_unlock();
}

void show_firebase(const std::string& status, bool connected) {
    if (!g_view || !bsp_display_lock(pdMS_TO_TICKS(500))) return;
    g_view->showFirebaseStatus(CONFIG_SONORO_FRAME_TOKEN, status, connected);
    g_cover_screen_visible = false;
    g_displayed_slot = -1;
    g_view_ready_slot = -1;
    bsp_display_unlock();
}

void show_idle(bool loading = false) {
    if (!g_view || !bsp_display_lock(pdMS_TO_TICKS(500))) return;
    g_view->showIdle(loading);
    g_cover_screen_visible = false;
    g_displayed_slot = -1;
    g_view_ready_slot = -1;
    bsp_display_unlock();
}

void set_initial_data_loading(bool loading) {
    if (!g_view || !bsp_display_lock(pdMS_TO_TICKS(500))) return;
    g_view->setInitialDataLoading(loading);
    bsp_display_unlock();
}

bool finish_song_on_home(int slot, uint32_t playback_generation) {
    xSemaphoreTake(g_slots_mutex, portMAX_DELAY);
    if (g_audio_requested_slot.load() != slot ||
        g_audio_request_generation.load() != playback_generation ||
        !g_view || !bsp_display_lock(pdMS_TO_TICKS(500))) {
        xSemaphoreGive(g_slots_mutex);
        return false;
    }
    g_audio_requested_slot.store(-1);
    g_view->showIdle();
    g_cover_screen_visible = false;
    g_displayed_slot = -1;
    g_view_ready_slot = -1;
    bsp_display_unlock();
    xSemaphoreGive(g_slots_mutex);
    return true;
}

void show_firebase_cover(int slot, const std::string& title, const std::string& artist) {
    if (!g_view || slot < 0 || slot >= static_cast<int>(g_cover_cache.size()) ||
        !g_cover_cache[static_cast<size_t>(slot)].pixels ||
        !bsp_display_lock(pdMS_TO_TICKS(500))) return;
    g_view->showFirebaseCover(CONFIG_SONORO_FRAME_TOKEN, slot + 1, title, artist,
                              &g_cover_cache[static_cast<size_t>(slot)].image);
    g_cover_screen_visible = true;
    g_displayed_slot = slot;
    g_view_ready_slot = slot;
    bsp_display_unlock();
}

void update_audio_indicator(int slot, const std::string& error = {}) {
    if (!g_view || g_selected_slot.load() != slot || g_displayed_slot.load() != slot ||
        !bsp_display_lock(pdMS_TO_TICKS(500))) return;
    g_view->setFirebaseAudioLoading(false, error);
    bsp_display_unlock();
}

struct AudioStartedContext {
    int slot;
    uint32_t generation;
};

void audio_started_callback(void* context) {
    const auto* request = static_cast<AudioStartedContext*>(context);
    if (g_audio_request_generation.load() == request->generation &&
        g_audio_requested_slot.load() == request->slot) {
        update_audio_indicator(request->slot);
    }
}

void queue_render_health_ping() {
    if (!g_events || !(xEventGroupGetBits(g_events) & WIFI_READY)) return;
    const uint32_t now_ms = static_cast<uint32_t>(
        xTaskGetTickCount() * portTICK_PERIOD_MS);
    uint32_t previous = g_last_render_health_ping_ms.load();
    while (previous == 0 || now_ms - previous >= 60000U) {
        const uint32_t stored = now_ms ? now_ms : 1U;
        if (g_last_render_health_ping_ms.compare_exchange_weak(previous, stored)) {
            xEventGroupSetBits(g_events, RENDER_HEALTH_PING);
            return;
        }
    }
}

void show_music_qr(bool return_after_timeout = true) {
    if (!g_view || !bsp_display_lock(pdMS_TO_TICKS(500))) return;
    g_view->showQr(return_after_timeout);
    bsp_display_unlock();
    queue_render_health_ping();
    if (return_after_timeout) {
        ESP_LOGI(TAG, "QR musical mostrado durante 20 segundos");
    } else {
        ESP_LOGI(TAG, "QR musical persistente mostrado porque RTDB no tiene selecciones");
    }
}

void show_empty_slot_qr() {
    xSemaphoreTake(g_slots_mutex, portMAX_DELAY);
    const bool all_empty = std::all_of(g_slots.begin(), g_slots.end(),
        [](const CoverSelection& slot) { return slot.title.empty(); });
    xSemaphoreGive(g_slots_mutex);
    if (!g_view || !bsp_display_lock(pdMS_TO_TICKS(500))) return;
    g_view->showQr(!all_empty);
    g_cover_screen_visible = false;
    g_displayed_slot = -1;
    g_view_ready_slot = -1;
    bsp_display_unlock();
    queue_render_health_ping();
}

bool music_qr_visible() {
    if (!g_view || !bsp_display_lock(pdMS_TO_TICKS(100))) return false;
    const bool visible = g_view->mode() == sonoro::View::Mode::Qr;
    bsp_display_unlock();
    return visible;
}

bool load_credentials() {
    nvs_handle_t handle;
    if (nvs_open(NVS_NAMESPACE, NVS_READONLY, &handle) != ESP_OK) return false;
    size_t ssid_size = g_ssid.size();
    size_t password_size = g_password.size();
    const esp_err_t ssid_result = nvs_get_str(handle, NVS_WIFI_SSID, g_ssid.data(), &ssid_size);
    const esp_err_t password_result = nvs_get_str(handle, NVS_WIFI_PASS, g_password.data(), &password_size);
    nvs_close(handle);
    g_has_saved_wifi = ssid_result == ESP_OK && password_result == ESP_OK && g_ssid[0] != '\0';
    if (!g_has_saved_wifi) {
        g_ssid.fill('\0');
        g_password.fill('\0');
    }
    return g_has_saved_wifi;
}

void make_ap_identity() {
    uint8_t mac[6]{};
    esp_read_mac(mac, ESP_MAC_WIFI_STA);
    std::snprintf(g_ap_ssid.data(), g_ap_ssid.size(), "Sonoro-Config-%02X%02X", mac[4], mac[5]);

    nvs_handle_t handle;
    if (nvs_open(NVS_NAMESPACE, NVS_READWRITE, &handle) == ESP_OK) {
        size_t length = g_ap_password.size();
        if (nvs_get_str(handle, NVS_AP_PASS, g_ap_password.data(), &length) != ESP_OK ||
            std::strlen(g_ap_password.data()) < 12) {
            static constexpr char alphabet[] = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789";
            for (size_t i = 0; i < 12; ++i) g_ap_password[i] = alphabet[esp_random() % (sizeof(alphabet) - 1)];
            g_ap_password[12] = '\0';
            nvs_set_str(handle, NVS_AP_PASS, g_ap_password.data());
            nvs_commit(handle);
        }
        nvs_close(handle);
    }
}

esp_err_t portal_root(httpd_req_t* request) {
    httpd_resp_set_type(request, "text/html; charset=utf-8");
    httpd_resp_set_hdr(request, "Cache-Control", "no-store");
    return httpd_resp_send(request, PORTAL_HTML, HTTPD_RESP_USE_STRLEN);
}

esp_err_t portal_networks(httpd_req_t* request) {
    const esp_err_t scan_result = esp_wifi_scan_start(nullptr, true);
    if (scan_result != ESP_OK) {
        httpd_resp_send_err(request, HTTPD_500_INTERNAL_SERVER_ERROR, "No se pudo escanear Wi-Fi");
        return ESP_OK;
    }
    uint16_t count = 0;
    if (esp_wifi_scan_get_ap_num(&count) != ESP_OK) count = 0;
    std::vector<wifi_ap_record_t> records(count);
    if (count && esp_wifi_scan_get_ap_records(&count, records.data()) != ESP_OK) count = 0;
    cJSON* array = cJSON_CreateArray();
    if (!array) return httpd_resp_send_err(request, HTTPD_500_INTERNAL_SERVER_ERROR, "Memoria agotada");
    for (uint16_t i = 0; i < count; ++i) {
        const std::string ssid(reinterpret_cast<const char*>(records[i].ssid),
                               strnlen(reinterpret_cast<const char*>(records[i].ssid), sizeof(records[i].ssid)));
        if (ssid.empty()) continue;
        cJSON* item = cJSON_CreateObject();
        cJSON_AddStringToObject(item, "ssid", ssid.c_str());
        cJSON_AddNumberToObject(item, "rssi", records[i].rssi);
        cJSON_AddItemToArray(array, item);
    }
    char* body = cJSON_PrintUnformatted(array);
    cJSON_Delete(array);
    if (!body) return httpd_resp_send_err(request, HTTPD_500_INTERNAL_SERVER_ERROR, "Memoria agotada");
    httpd_resp_set_type(request, "application/json");
    const esp_err_t result = httpd_resp_sendstr(request, body);
    cJSON_free(body);
    return result;
}

esp_err_t portal_connect(httpd_req_t* request) {
    if (request->content_len <= 0 || request->content_len > HTTP_BODY_LIMIT) {
        httpd_resp_send_err(request, HTTPD_400_BAD_REQUEST, "Solicitud no válida");
        return ESP_OK;
    }
    std::string body(static_cast<size_t>(request->content_len), '\0');
    size_t received = 0;
    while (received < body.size()) {
        const int bytes = httpd_req_recv(request, body.data() + received, body.size() - received);
        if (bytes <= 0) return httpd_resp_send_err(request, HTTPD_400_BAD_REQUEST, "Solicitud incompleta");
        received += static_cast<size_t>(bytes);
    }
    cJSON* json = cJSON_ParseWithLength(body.c_str(), body.size());
    const cJSON* ssid = json ? cJSON_GetObjectItemCaseSensitive(json, "ssid") : nullptr;
    const cJSON* password = json ? cJSON_GetObjectItemCaseSensitive(json, "password") : nullptr;
    if (!cJSON_IsString(ssid) || !ssid->valuestring || !cJSON_IsString(password) || !password->valuestring ||
        std::strlen(ssid->valuestring) == 0 || std::strlen(ssid->valuestring) >= g_candidate_ssid.size() ||
        std::strlen(password->valuestring) > 63) {
        cJSON_Delete(json);
        httpd_resp_send_err(request, HTTPD_400_BAD_REQUEST, "Red o contraseña no válida");
        return ESP_OK;
    }
    std::strncpy(g_candidate_ssid.data(), ssid->valuestring, g_candidate_ssid.size() - 1);
    std::strncpy(g_candidate_password.data(), password->valuestring, g_candidate_password.size() - 1);
    cJSON_Delete(json);

    wifi_config_t station{};
    std::memcpy(station.sta.ssid, g_candidate_ssid.data(), std::strlen(g_candidate_ssid.data()));
    std::memcpy(station.sta.password, g_candidate_password.data(), std::strlen(g_candidate_password.data()));
    station.sta.threshold.authmode = WIFI_AUTH_OPEN;
    g_disconnect_count = 0;
    g_provisioning = true;
    esp_err_t result = esp_wifi_set_mode(WIFI_MODE_APSTA);
    if (result == ESP_OK) result = esp_wifi_set_config(WIFI_IF_STA, &station);
    if (result == ESP_OK) result = esp_wifi_connect();
    if (result != ESP_OK) {
        g_provisioning = false;
        g_candidate_ssid.fill('\0');
        g_candidate_password.fill('\0');
        httpd_resp_send_err(request, HTTPD_500_INTERNAL_SERVER_ERROR, "No se pudo iniciar la conexión");
        return ESP_OK;
    }
    httpd_resp_set_type(request, "application/json");
    return httpd_resp_sendstr(request, "{\"accepted\":true}");
}

esp_err_t register_portal_uri(const char* path, httpd_method_t method,
                              esp_err_t (*handler)(httpd_req_t*)) {
    httpd_uri_t uri{};
    uri.uri = path;
    uri.method = method;
    uri.handler = handler;
    return httpd_register_uri_handler(g_http_server, &uri);
}

bool start_http_portal() {
    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    config.server_port = 80;
    config.max_uri_handlers = 12;
    config.uri_match_fn = httpd_uri_match_wildcard;
    if (httpd_start(&g_http_server, &config) != ESP_OK) return false;
    if (register_portal_uri("/networks", HTTP_GET, portal_networks) != ESP_OK ||
        register_portal_uri("/connect", HTTP_POST, portal_connect) != ESP_OK ||
        register_portal_uri("/", HTTP_GET, portal_root) != ESP_OK ||
        register_portal_uri("/*", HTTP_GET, portal_root) != ESP_OK) {
        httpd_stop(g_http_server);
        g_http_server = nullptr;
        return false;
    }
    return true;
}

bool make_dns_answer(const uint8_t* query, size_t query_len, uint8_t* response, size_t& response_len) {
    if (query_len < 17) return false;
    const uint16_t questions = (static_cast<uint16_t>(query[4]) << 8) | query[5];
    if (questions != 1) return false;
    size_t end = 12;
    while (end < query_len && query[end] != 0) {
        const uint8_t label_size = query[end];
        if (label_size > 63 || end + label_size + 1 >= query_len) return false;
        end += label_size + 1;
    }
    if (end + 5 > query_len) return false;
    const uint16_t type = (static_cast<uint16_t>(query[end + 1]) << 8) | query[end + 2];
    const uint16_t klass = (static_cast<uint16_t>(query[end + 3]) << 8) | query[end + 4];
    if (klass != 1) return false;
    const size_t question_size = end + 5 - 12;
    std::memcpy(response, query, 12 + question_size);
    response[2] = 0x81;
    response[3] = 0x80;
    response[6] = 0;
    response[7] = type == 1 ? 1 : 0;
    response[8] = response[9] = response[10] = response[11] = 0;
    response_len = 12 + question_size;
    if (type == 1) {
        const uint8_t record[] = {0xc0, 0x0c, 0, 1, 0, 1, 0, 0, 0, 30, 0, 4, 192, 168, 4, 1};
        std::memcpy(response + response_len, record, sizeof(record));
        response_len += sizeof(record);
    }
    return true;
}

void dns_server_task(void*) {
    const int socket_fd = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (socket_fd < 0) { g_dns_task = nullptr; vTaskDelete(nullptr); }
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_port = htons(53);
    address.sin_addr.s_addr = htonl(INADDR_ANY);
    timeval timeout{1, 0};
    setsockopt(socket_fd, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout));
    if (bind(socket_fd, reinterpret_cast<sockaddr*>(&address), sizeof(address)) != 0) {
        close(socket_fd); g_dns_task = nullptr; vTaskDelete(nullptr);
    }
    std::array<uint8_t, 512> query{};
    std::array<uint8_t, 512> response{};
    while (!(xEventGroupGetBits(g_events) & PORTAL_STOP)) {
        sockaddr_in client{};
        socklen_t client_size = sizeof(client);
        const int length = recvfrom(socket_fd, query.data(), query.size(), 0,
                                    reinterpret_cast<sockaddr*>(&client), &client_size);
        if (length <= 0) continue;
        size_t response_size = 0;
        if (make_dns_answer(query.data(), static_cast<size_t>(length), response.data(), response_size)) {
            sendto(socket_fd, response.data(), response_size, 0,
                   reinterpret_cast<sockaddr*>(&client), client_size);
        }
    }
    close(socket_fd);
    g_dns_task = nullptr;
    vTaskDelete(nullptr);
}

void start_dns_server() {
    if (g_events) xEventGroupClearBits(g_events, PORTAL_STOP);
    if (xTaskCreate(dns_server_task, "sonoro_dns", 3072, nullptr, 4, &g_dns_task) != pdPASS) {
        g_dns_task = nullptr;
    }
}

void stop_portal() {
    if (g_events) xEventGroupSetBits(g_events, PORTAL_STOP);
    for (int i = 0; g_dns_task && i < 15; ++i) vTaskDelay(pdMS_TO_TICKS(100));
    if (g_http_server) { httpd_stop(g_http_server); g_http_server = nullptr; }
}

void start_setup_ap() {
    if (!g_ap_netif) g_ap_netif = esp_netif_create_default_wifi_ap();
    make_ap_identity();
    wifi_config_t access_point{};
    std::strncpy(reinterpret_cast<char*>(access_point.ap.ssid), g_ap_ssid.data(), sizeof(access_point.ap.ssid) - 1);
    std::strncpy(reinterpret_cast<char*>(access_point.ap.password), g_ap_password.data(), sizeof(access_point.ap.password) - 1);
    access_point.ap.ssid_len = std::strlen(g_ap_ssid.data());
    access_point.ap.channel = 1;
    access_point.ap.max_connection = 4;
    access_point.ap.authmode = WIFI_AUTH_WPA2_PSK;
    if (esp_wifi_set_mode(WIFI_MODE_APSTA) != ESP_OK ||
        esp_wifi_set_config(WIFI_IF_AP, &access_point) != ESP_OK ||
        esp_wifi_start() != ESP_OK) {
        ESP_LOGE(TAG, "No se pudo iniciar el punto de acceso de configuración");
        show_wifi_setup("No se pudo iniciar la red temporal.");
        return;
    }
    esp_netif_ip_info_t ip{};
    if (esp_netif_get_ip_info(g_ap_netif, &ip) == ESP_OK) {
        esp_netif_dns_info_t dns{};
        dns.ip.type = ESP_IPADDR_TYPE_V4;
        dns.ip.u_addr.ip4 = ip.ip;
        esp_netif_set_dns_info(g_ap_netif, ESP_NETIF_DNS_MAIN, &dns);
    }
    if (!start_http_portal()) ESP_LOGE(TAG, "No se pudo iniciar el portal HTTP local");
    start_dns_server();
    show_wifi_setup();
    ESP_LOGI(TAG, "Portal local iniciado en la red temporal; la clave solo se muestra en pantalla");
}

struct HttpBody {
    std::string data;
    size_t limit = RTDB_BODY_LIMIT;
    bool too_large = false;
};

struct RadioImageBody {
    uint8_t* data = nullptr;
    size_t size = 0;
    size_t capacity = 0;
    bool too_large = false;
    bool redirect_location_seen = false;
    std::string redirect_url;
};

esp_err_t collect_http_body(esp_http_client_event_t* event) {
    if (event->event_id == HTTP_EVENT_ON_DATA && event->data && event->data_len > 0) {
        auto* body = static_cast<HttpBody*>(event->user_data);
        if (body->data.size() + static_cast<size_t>(event->data_len) > body->limit) {
            body->too_large = true;
            return ESP_FAIL;
        }
        body->data.append(static_cast<const char*>(event->data), static_cast<size_t>(event->data_len));
    }
    return ESP_OK;
}

esp_err_t collect_radio_image(esp_http_client_event_t* event) {
    auto* body = static_cast<RadioImageBody*>(event->user_data);
    if (event->event_id == HTTP_EVENT_ON_HEADER && event->header_key && event->header_value &&
        strcasecmp(event->header_key, "Location") == 0) {
        body->redirect_url = event->header_value;
        body->redirect_location_seen = true;
        return ESP_OK;
    }
    if (event->event_id != HTTP_EVENT_ON_DATA || !event->data || event->data_len <= 0) return ESP_OK;
    const size_t incoming = static_cast<size_t>(event->data_len);
    if (incoming > RADIO_IMAGE_BODY_LIMIT - std::min(body->size, RADIO_IMAGE_BODY_LIMIT)) {
        body->too_large = true;
        return ESP_FAIL;
    }
    const size_t needed = body->size + incoming;
    if (needed > body->capacity) {
        const size_t capacity = std::min(RADIO_IMAGE_BODY_LIMIT,
            std::max(needed, body->capacity ? body->capacity * 2 : size_t{4096}));
        auto* expanded = static_cast<uint8_t*>(heap_caps_realloc(
            body->data, capacity, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
        if (!expanded) {
            body->too_large = true;
            return ESP_ERR_NO_MEM;
        }
        body->data = expanded;
        body->capacity = capacity;
    }
    std::memcpy(body->data + body->size, event->data, incoming);
    body->size = needed;
    return ESP_OK;
}

std::string frame_hash(const char* identifier) {
    uint8_t digest[32]{};
    if (mbedtls_sha256(reinterpret_cast<const unsigned char*>(identifier),
                       std::strlen(identifier), digest, 0) != 0) return {};
    char output[65];
    for (size_t i = 0; i < sizeof(digest); ++i) std::snprintf(output + i * 2, 3, "%02x", digest[i]);
    output[64] = '\0';
    return output;
}

std::string url_encode(const std::string& value) {
    static constexpr char HEX[] = "0123456789ABCDEF";
    std::string encoded;
    encoded.reserve(value.size() * 3);
    for (const unsigned char byte : value) {
        if ((byte >= 'a' && byte <= 'z') || (byte >= 'A' && byte <= 'Z') ||
            (byte >= '0' && byte <= '9') || byte == '-' || byte == '_' || byte == '.' || byte == '~') {
            encoded.push_back(static_cast<char>(byte));
        } else {
            encoded.push_back('%');
            encoded.push_back(HEX[byte >> 4]);
            encoded.push_back(HEX[byte & 0x0f]);
        }
    }
    return encoded;
}

bool storage_key_from_url(const std::string& url, const std::string& hash,
                          std::string& image_key) {
    const std::string bucket = CONFIG_SONORO_FIREBASE_STORAGE_BUCKET;
    if (bucket.empty()) return false;
    const std::string prefix = "https://firebasestorage.googleapis.com/v0/b/" +
        url_encode(bucket) + "/o/";
    if (url.compare(0, prefix.size(), prefix) != 0) return false;
    const size_t query = url.find('?', prefix.size());
    if (query == std::string::npos || query == prefix.size()) return false;
    const std::string encoded_key = url.substr(prefix.size(), query - prefix.size());
    image_key.clear();
    image_key.reserve(encoded_key.size());
    for (size_t i = 0; i < encoded_key.size(); ++i) {
        const char value = encoded_key[i];
        if (value == '%') {
            if (i + 2 >= encoded_key.size()) return false;
            const auto hex_value = [](char digit) -> int {
                if (digit >= '0' && digit <= '9') return digit - '0';
                if (digit >= 'A' && digit <= 'F') return digit - 'A' + 10;
                if (digit >= 'a' && digit <= 'f') return digit - 'a' + 10;
                return -1;
            };
            const int high = hex_value(encoded_key[i + 1]);
            const int low = hex_value(encoded_key[i + 2]);
            if (high < 0 || low < 0) return false;
            image_key.push_back(static_cast<char>((high << 4) | low));
            i += 2;
        } else {
            const bool unreserved = (value >= 'a' && value <= 'z') ||
                (value >= 'A' && value <= 'Z') || (value >= '0' && value <= '9') ||
                value == '-' || value == '_' || value == '.' || value == '~';
            if (!unreserved) return false;
            image_key.push_back(value);
        }
    }
    const std::string expected_prefix = "private/frames/" + hash + "/";
    return image_key.rfind(expected_prefix, 0) == 0 &&
        image_key.size() >= 4 && image_key.compare(image_key.size() - 4, 4, ".jpg") == 0;
}

bool decode_jpeg_with_stb(const std::string& data, uint8_t*& pixels,
                          lv_image_dsc_t& image) {
    pixels = nullptr;
    if (data.size() > static_cast<size_t>(INT_MAX)) return false;
    int width = 0;
    int height = 0;
    int components = 0;
    if (!stbi_info_from_memory(reinterpret_cast<const stbi_uc*>(data.data()),
                               static_cast<int>(data.size()),
                               &width, &height, &components) ||
        width <= 0 || height <= 0 || width > 512 || height > 512) {
        return false;
    }
    int decoded_width = 0;
    int decoded_height = 0;
    int decoded_components = 0;
    stbi_uc* rgba = stbi_load_from_memory(reinterpret_cast<const stbi_uc*>(data.data()),
        static_cast<int>(data.size()), &decoded_width, &decoded_height,
        &decoded_components, 4);
    if (!rgba || decoded_width != width || decoded_height != height) {
        stbi_image_free(rgba);
        return false;
    }
    const size_t pixel_count = static_cast<size_t>(width) * height;
    const size_t output_size = pixel_count * 2;
    pixels = static_cast<uint8_t*>(heap_caps_malloc(output_size,
        MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
    if (!pixels) {
        stbi_image_free(rgba);
        return false;
    }
    for (size_t index = 0; index < pixel_count; ++index) {
        const uint8_t alpha = rgba[index * 4 + 3];
        const uint8_t red = static_cast<uint8_t>((rgba[index * 4] * alpha + 0xee * (255 - alpha)) / 255);
        const uint8_t green = static_cast<uint8_t>((rgba[index * 4 + 1] * alpha + 0xe5 * (255 - alpha)) / 255);
        const uint8_t blue = static_cast<uint8_t>((rgba[index * 4 + 2] * alpha + 0xda * (255 - alpha)) / 255);
        const uint16_t rgb565 = static_cast<uint16_t>(((red >> 3) << 11) |
            ((green >> 2) << 5) | (blue >> 3));
        pixels[index * 2] = static_cast<uint8_t>(rgb565 & 0xff);
        pixels[index * 2 + 1] = static_cast<uint8_t>(rgb565 >> 8);
    }
    stbi_image_free(rgba);
    image = {};
    image.header.magic = LV_IMAGE_HEADER_MAGIC;
    image.header.cf = LV_COLOR_FORMAT_RGB565;
    image.header.w = static_cast<uint32_t>(width);
    image.header.h = static_cast<uint32_t>(height);
    image.header.stride = static_cast<uint32_t>(width * 2);
    image.data_size = output_size;
    image.data = pixels;
    return true;
}

bool read_cover(const std::string& image_key, const std::string& hash,
                uint8_t*& pixels, lv_image_dsc_t& image) {
    NetworkGuard network_guard;
    if (!network_guard) return false;
    const std::string expected_prefix = "private/frames/" + hash + "/";
    if (image_key.rfind(expected_prefix, 0) != 0 ||
        !(image_key.size() >= 4 && image_key.compare(image_key.size() - 4, 4, ".jpg") == 0) ||
        std::strlen(CONFIG_SONORO_FIREBASE_STORAGE_BUCKET) == 0) {
        return false;
    }

    const std::string url = "https://firebasestorage.googleapis.com/v0/b/" +
        url_encode(CONFIG_SONORO_FIREBASE_STORAGE_BUCKET) + "/o/" + url_encode(image_key) + "?alt=media";
    HttpBody body{{}, COVER_BODY_LIMIT};
    esp_http_client_config_t config{};
    config.url = url.c_str();
    config.event_handler = collect_http_body;
    config.user_data = &body;
    config.timeout_ms = 20000;
    config.crt_bundle_attach = esp_crt_bundle_attach;
    config.buffer_size = 4096;
    esp_http_client_handle_t client = esp_http_client_init(&config);
    if (!client) return false;
    const esp_err_t request_result = esp_http_client_perform(client);
    const int http_status = esp_http_client_get_status_code(client);
    esp_http_client_cleanup(client);
    if (request_result != ESP_OK || body.too_large || http_status != 200 || body.data.empty()) return false;

    esp_jpeg_image_cfg_t jpeg_config{};
    jpeg_config.indata = reinterpret_cast<uint8_t*>(body.data.data());
    jpeg_config.indata_size = body.data.size();
    jpeg_config.out_format = JPEG_IMAGE_FORMAT_RGB565;
    jpeg_config.out_scale = JPEG_IMAGE_SCALE_0;
    // LVGL's RGB565 image data uses little-endian pixel bytes on this target.
    jpeg_config.flags.swap_color_bytes = 0;
    esp_jpeg_image_output_t output{};
    if (esp_jpeg_get_image_info(&jpeg_config, &output) != ESP_OK ||
        output.width == 0 || output.height == 0 || output.width > 512 || output.height > 512 ||
        output.output_len == 0 || output.output_len > 512U * 512U * 2U) {
        if (decode_jpeg_with_stb(body.data, pixels, image)) {
            ESP_LOGI(TAG, "JPEG progresivo decodificado con stb_image");
            return true;
        }
        return false;
    }

    pixels = static_cast<uint8_t*>(heap_caps_malloc(output.output_len, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
    if (!pixels) return false;
    jpeg_config.outbuf = pixels;
    jpeg_config.outbuf_size = output.output_len;
    if (esp_jpeg_decode(&jpeg_config, &output) != ESP_OK) {
        heap_caps_free(pixels);
        pixels = nullptr;
        if (decode_jpeg_with_stb(body.data, pixels, image)) {
            ESP_LOGI(TAG, "JPEG no compatible con esp_jpeg decodificado con stb_image");
            return true;
        }
        return false;
    }

    image = {};
    image.header.magic = LV_IMAGE_HEADER_MAGIC;
    image.header.cf = LV_COLOR_FORMAT_RGB565;
    image.header.w = output.width;
    image.header.h = output.height;
    image.header.stride = output.width * 2;
    image.data_size = output.output_len;
    image.data = pixels;
    return true;
}

bool read_home_image_key(const std::string& hash, std::string& image_key) {
    image_key.clear();
    NetworkGuard network_guard;
    if (!network_guard) return false;
    const std::string database_url = CONFIG_SONORO_FIREBASE_DATABASE_URL;
    std::string url = database_url;
    while (!url.empty() && url.back() == '/') url.pop_back();
    url += "/frames/" + hash + "/home_image.json";

    HttpBody body{{}, 4096};
    esp_http_client_config_t config{};
    config.url = url.c_str();
    config.event_handler = collect_http_body;
    config.user_data = &body;
    config.timeout_ms = 12000;
    config.crt_bundle_attach = esp_crt_bundle_attach;
    config.buffer_size = 2048;
    esp_http_client_handle_t client = esp_http_client_init(&config);
    if (!client) return false;
    const esp_err_t request_result = esp_http_client_perform(client);
    const int http_status = esp_http_client_get_status_code(client);
    esp_http_client_cleanup(client);
    if (request_result != ESP_OK || body.too_large || http_status != 200) {
        ESP_LOGW(TAG, "No se pudo leer home_image: %s, HTTP %d",
                 esp_err_to_name(request_result), http_status);
        return false;
    }
    if (body.data == "null") return true;
    cJSON* root = cJSON_ParseWithLength(body.data.c_str(), body.data.size());
    if (!cJSON_IsObject(root)) {
        cJSON_Delete(root);
        ESP_LOGW(TAG, "home_image no tiene el formato esperado");
        return false;
    }
    const cJSON* key = cJSON_GetObjectItemCaseSensitive(root, "image_key");
    if (cJSON_IsString(key) && key->valuestring) {
        image_key = key->valuestring;
    } else {
        const cJSON* url = cJSON_GetObjectItemCaseSensitive(root, "image_url");
        if (!cJSON_IsString(url) || !url->valuestring ||
            !storage_key_from_url(url->valuestring, hash, image_key)) {
            cJSON_Delete(root);
            ESP_LOGW(TAG, "home_image no contiene una clave/URL Storage válida para este cuadro");
            return false;
        }
    }
    cJSON_Delete(root);
    return true;
}

bool update_home_image(const std::string& image_key, const std::string& hash) {
    if (image_key == g_home_image_cache.key) return true;
    uint8_t* pixels = nullptr;
    lv_image_dsc_t image{};
    if (!image_key.empty() && !read_cover(image_key, hash, pixels, image)) {
        ESP_LOGW(TAG, "No se pudo descargar la imagen de reposo; se conserva la imagen actual");
        return false;
    }
    if (!g_view || !bsp_display_lock(pdMS_TO_TICKS(1000))) {
        heap_caps_free(pixels);
        return false;
    }
    uint8_t* previous_pixels = g_home_image_cache.pixels;
    g_home_image_cache.key = image_key;
    g_home_image_cache.pixels = pixels;
    g_home_image_cache.image = image;
    g_view->setDecorativeImage(image_key.empty() ? nullptr : &g_home_image_cache.image);
    bsp_display_unlock();
    heap_caps_free(previous_pixels);
    if (image_key.empty()) {
        ESP_LOGI(TAG, "Imagen de reposo predefinida restaurada");
    } else {
        ESP_LOGI(TAG, "Imagen de reposo personalizada cargada desde Storage");
    }
    return true;
}

bool public_ipv4_address(uint32_t address) {
    const uint32_t ip = ntohl(address);
    const uint8_t a = static_cast<uint8_t>(ip >> 24);
    const uint8_t b = static_cast<uint8_t>(ip >> 16);
    return a != 0 && a != 10 && a != 127 && a < 224 &&
           !(a == 100 && b >= 64 && b <= 127) &&
           !(a == 169 && b == 254) &&
           !(a == 172 && b >= 16 && b <= 31) &&
           !(a == 192 && b == 168) &&
           !(a == 198 && (b == 18 || b == 19));
}

bool valid_public_https_image_url(const std::string& url) {
    constexpr char HTTPS_PREFIX[] = "https://";
    if (url.size() <= sizeof(HTTPS_PREFIX) - 1 || url.size() > 1000 ||
        url.compare(0, sizeof(HTTPS_PREFIX) - 1, HTTPS_PREFIX) != 0 ||
        url.find_first_of(" \t\r\n#") != std::string::npos) return false;
    const size_t authority_start = sizeof(HTTPS_PREFIX) - 1;
    const size_t authority_end = url.find_first_of("/?", authority_start);
    std::string authority = url.substr(authority_start,
        (authority_end == std::string::npos ? url.size() : authority_end) - authority_start);
    if (authority.empty() || authority.find('@') != std::string::npos) return false;
    const size_t port = authority.find(':');
    const std::string host = authority.substr(0, port);
    if (host.empty() || host.find('[') != std::string::npos) return false;

    addrinfo hints{};
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    addrinfo* addresses = nullptr;
    if (getaddrinfo(host.c_str(), nullptr, &hints, &addresses) != 0 || !addresses) return false;
    bool has_public_address = false;
    bool only_public_addresses = true;
    for (addrinfo* address = addresses; address; address = address->ai_next) {
        if (address->ai_family != AF_INET || !address->ai_addr) continue;
        const auto* ipv4 = reinterpret_cast<const sockaddr_in*>(address->ai_addr);
        const bool is_public = public_ipv4_address(ipv4->sin_addr.s_addr);
        has_public_address = has_public_address || is_public;
        only_public_addresses = only_public_addresses && is_public;
    }
    freeaddrinfo(addresses);
    return has_public_address && only_public_addresses;
}

bool read_radio_image(const std::string& image_url, uint8_t*& pixels,
                      lv_image_dsc_t& image, const char** failure = nullptr) {
    pixels = nullptr;
    NetworkGuard network_guard;
    if (!network_guard) {
        if (failure) *failure = "acceso de red ocupado";
        return false;
    }
    if (!valid_public_https_image_url(image_url)) {
        if (failure) *failure = "URL no HTTPS, DNS IPv4 o destino no público";
        return false;
    }

    RadioImageBody body{};
    esp_http_client_config_t config{};
    config.url = image_url.c_str();
    config.event_handler = collect_radio_image;
    config.user_data = &body;
    config.timeout_ms = 12000;
    config.crt_bundle_attach = esp_crt_bundle_attach;
    config.buffer_size = 2048;
    config.disable_auto_redirect = true;
    config.addr_type = HTTP_ADDR_TYPE_INET;
    esp_http_client_handle_t client = esp_http_client_init(&config);
    if (!client) {
        if (failure) *failure = "no se pudo crear el cliente HTTP";
        return false;
    }
    esp_err_t request_result = ESP_FAIL;
    int http_status = 0;
    for (int redirect = 0; redirect <= 3; ++redirect) {
        body.redirect_url.clear();
        body.redirect_location_seen = false;
        request_result = esp_http_client_perform(client);
        http_status = esp_http_client_get_status_code(client);
        if (request_result != ESP_OK || (http_status < 300 || http_status >= 400)) break;
        if (redirect == 3 || !body.redirect_location_seen ||
            !valid_public_https_image_url(body.redirect_url) ||
            esp_http_client_set_redirection(client) != ESP_OK) {
            request_result = ESP_FAIL;
            break;
        }
        heap_caps_free(body.data);
        body.data = nullptr;
        body.size = 0;
        body.capacity = 0;
        body.too_large = false;
    }
    esp_http_client_cleanup(client);
    if (request_result != ESP_OK || body.too_large || http_status != 200 || body.size == 0) {
        heap_caps_free(body.data);
        if (failure) *failure = body.too_large ? "imagen supera 256 KiB" :
            http_status >= 300 && http_status < 400 && !body.redirect_location_seen
                ? "redirección sin cabecera Location" :
            request_result != ESP_OK ? esp_err_to_name(request_result) :
            http_status != 200 ? "respuesta HTTP no válida" : "respuesta vacía";
        return false;
    }

    int width = 0;
    int height = 0;
    int source_components = 0;
    if (body.size > static_cast<size_t>(INT_MAX) ||
        !stbi_info_from_memory(body.data, static_cast<int>(body.size),
                               &width, &height, &source_components) ||
        width <= 0 || height <= 0 || width > 512 || height > 512) {
        heap_caps_free(body.data);
        if (failure) *failure = "formato no compatible o dimensiones fuera de límite (512 x 512)";
        return false;
    }
    int decoded_width = 0;
    int decoded_height = 0;
    int decoded_components = 0;
    stbi_uc* rgba = stbi_load_from_memory(body.data, static_cast<int>(body.size),
        &decoded_width, &decoded_height, &decoded_components, 4);
    heap_caps_free(body.data);
    if (!rgba || decoded_width != width || decoded_height != height) {
        stbi_image_free(rgba);
        if (failure) *failure = "falló la decodificación PNG/JPEG";
        return false;
    }

    const size_t pixel_count = static_cast<size_t>(width) * height;
    const size_t output_size = pixel_count * 2;
    pixels = static_cast<uint8_t*>(heap_caps_malloc(output_size,
        MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
    if (!pixels) {
        stbi_image_free(rgba);
        if (failure) *failure = "PSRAM insuficiente para la imagen";
        return false;
    }
    for (size_t index = 0; index < pixel_count; ++index) {
        const uint8_t alpha = rgba[index * 4 + 3];
        const uint8_t red = static_cast<uint8_t>((rgba[index * 4] * alpha + 0xee * (255 - alpha)) / 255);
        const uint8_t green = static_cast<uint8_t>((rgba[index * 4 + 1] * alpha + 0xe5 * (255 - alpha)) / 255);
        const uint8_t blue = static_cast<uint8_t>((rgba[index * 4 + 2] * alpha + 0xda * (255 - alpha)) / 255);
        const uint16_t rgb565 = static_cast<uint16_t>(((red >> 3) << 11) |
            ((green >> 2) << 5) | (blue >> 3));
        pixels[index * 2] = static_cast<uint8_t>(rgb565 & 0xff);
        pixels[index * 2 + 1] = static_cast<uint8_t>(rgb565 >> 8);
    }
    stbi_image_free(rgba);
    image = {};
    image.header.magic = LV_IMAGE_HEADER_MAGIC;
    image.header.cf = LV_COLOR_FORMAT_RGB565;
    image.header.w = static_cast<uint32_t>(width);
    image.header.h = static_cast<uint32_t>(height);
    image.header.stride = static_cast<uint32_t>(width * 2);
    image.data_size = output_size;
    image.data = pixels;
    return true;
}

std::string image_cache_key(const CoverSelection& selection) {
    if (selection.kind == "station") {
        return selection.radio_image_url.empty() ? std::string{} : "radio:" + selection.radio_image_url;
    }
    return selection.image_key;
}

bool read_selection_image(const CoverSelection& selection, const std::string& hash,
                          uint8_t*& pixels, lv_image_dsc_t& image,
                          const char** failure = nullptr) {
    if (selection.kind == "station") {
        return read_radio_image(selection.radio_image_url, pixels, image, failure);
    }
    return read_cover(selection.image_key, hash, pixels, image);
}

bool read_rtdb(std::array<CoverSelection, 3>& covers, std::string& status) {
    NetworkGuard network_guard;
    if (!network_guard) {
        status = "No se pudo reservar el acceso de red.";
        return false;
    }
    const std::string database_url = CONFIG_SONORO_FIREBASE_DATABASE_URL;
    const std::string identifier = CONFIG_SONORO_FRAME_TOKEN;
    if (database_url.rfind("https://", 0) != 0 || identifier.empty()) {
        status = "Wi-Fi está conectado. Falta configurar la URL pública de RTDB en menuconfig.";
        return false;
    }
    const std::string hash = frame_hash(identifier.c_str());
    if (hash.empty()) {
        status = "No se pudo preparar la consulta de Firebase.";
        return false;
    }
    std::string url = database_url;
    while (!url.empty() && url.back() == '/') url.pop_back();
    url += "/frames/" + hash + "/slots.json";

    HttpBody body{{}, RTDB_BODY_LIMIT};
    esp_http_client_config_t config{};
    config.url = url.c_str();
    config.event_handler = collect_http_body;
    config.user_data = &body;
    config.timeout_ms = 15000;
    config.crt_bundle_attach = esp_crt_bundle_attach;
    config.buffer_size = 4096;
    esp_http_client_handle_t client = esp_http_client_init(&config);
    if (!client) {
        status = "No se pudo iniciar la conexión segura.";
        return false;
    }
    const esp_err_t request_result = esp_http_client_perform(client);
    const int http_status = esp_http_client_get_status_code(client);
    esp_http_client_cleanup(client);
    if (request_result != ESP_OK || body.too_large || http_status != 200) {
        ESP_LOGW(TAG, "RTDB GET falló: %s, HTTP %d, bytes=%u, límite=%d",
                 esp_err_to_name(request_result), http_status,
                 static_cast<unsigned>(body.data.size()), body.too_large);
        status = "No se pudo leer RTDB. Se volverá a intentar.";
        return false;
    }

    cJSON* slots = cJSON_ParseWithLength(body.data.c_str(), body.data.size());
    const std::string empty_status = "Firebase responde; " + identifier + " todavía no tiene selecciones.";
    if ((!slots && body.data == "null") || cJSON_IsNull(slots)) {
        cJSON_Delete(slots);
        status = empty_status;
        return true;
    }
    if (!cJSON_IsObject(slots)) {
        cJSON_Delete(slots);
        status = "Firebase respondió con un formato no esperado.";
        return false;
    }
    int count = 0;
    std::string titles;
    for (int i = 0; i < 3; ++i) {
        char key[8];
        std::snprintf(key, sizeof(key), "slot-%d", i);
        const cJSON* slot = cJSON_GetObjectItemCaseSensitive(slots, key);
        if (!cJSON_IsObject(slot)) continue;
        const cJSON* title = cJSON_GetObjectItemCaseSensitive(slot, "title");
        const cJSON* kind = cJSON_GetObjectItemCaseSensitive(slot, "kind");
        const cJSON* image_key = cJSON_GetObjectItemCaseSensitive(slot, "image_key");
        const cJSON* audio_key = cJSON_GetObjectItemCaseSensitive(slot, "audio_key");
        if (!cJSON_IsString(title) || !title->valuestring) continue;
        ++count;
        if (!titles.empty()) titles += "\n";
        titles += std::to_string(i + 1) + ". " + title->valuestring;
        covers[i].title = title->valuestring;
        const cJSON* artist = cJSON_GetObjectItemCaseSensitive(slot, "artist");
        if (cJSON_IsString(artist) && artist->valuestring) covers[i].artist = artist->valuestring;
        covers[i].kind = cJSON_IsString(kind) && kind->valuestring ? kind->valuestring : "song";
        const bool song_kind = covers[i].kind == "song";
        if (song_kind && cJSON_IsString(image_key) && image_key->valuestring) {
            covers[i].image_key = image_key->valuestring;
        }
        if (song_kind && cJSON_IsString(audio_key) && audio_key->valuestring) {
            covers[i].audio_key = audio_key->valuestring;
        }
        if (covers[i].kind == "station") {
            const cJSON* url = cJSON_GetObjectItemCaseSensitive(slot, "url");
            if (cJSON_IsString(url) && url->valuestring) covers[i].radio_url = url->valuestring;
            const cJSON* codec = cJSON_GetObjectItemCaseSensitive(slot, "codec");
            if (cJSON_IsString(codec) && codec->valuestring) covers[i].radio_codec = codec->valuestring;
            const cJSON* favicon = cJSON_GetObjectItemCaseSensitive(slot, "favicon");
            if (cJSON_IsString(favicon) && favicon->valuestring) {
                covers[i].radio_image_url = favicon->valuestring;
            }
        }
    }
    cJSON_Delete(slots);
    if (count == 0) status = empty_status;
    else status = std::to_string(count) + " selección(es) publicada(s):\n" + titles;
    return true;
}

void show_selected_slot() {
    const int slot = g_selected_slot.load();
    if (slot < 0 || slot >= static_cast<int>(g_slots.size())) {
        show_idle();
        return;
    }
    const CoverSelection& selection = g_slots[static_cast<size_t>(slot)];
    const std::string image_key = image_cache_key(selection);
    if (image_key.empty()) {
        const std::string detail = selection.title.empty()
            ? "El hueco " + std::to_string(slot + 1) + " está vacío."
            : selection.kind == "station"
                ? "La emisora no tiene logotipo disponible."
                : "El hueco " + std::to_string(slot + 1) + " no tiene portada descargable.";
        show_firebase(detail, true);
        g_view_ready_slot = slot;
        return;
    }
    CoverCache& cache = g_cover_cache[static_cast<size_t>(slot)];
    if (image_key == cache.key && cache.pixels) {
        if (!g_cover_screen_visible || g_displayed_slot != slot) {
            show_firebase_cover(slot, selection.title, selection.artist);
        }
        return;
    }

    uint8_t* pixels = nullptr;
    lv_image_dsc_t image{};
    const std::string hash = frame_hash(CONFIG_SONORO_FRAME_TOKEN);
    if (!read_selection_image(selection, hash, pixels, image)) {
        if (g_selected_slot.load() != slot) return;
        show_firebase(selection.kind == "station"
            ? "No se pudo cargar el logotipo de la emisora."
            : "No se pudo cargar la portada del hueco " + std::to_string(slot + 1) + ".", true);
        g_view_ready_slot = slot;
        return;
    }
    if (g_selected_slot.load() != slot) {
        heap_caps_free(pixels);
        return;
    }
    if (!g_view || !bsp_display_lock(pdMS_TO_TICKS(500))) {
        heap_caps_free(pixels);
        return;
    }
    uint8_t* previous_pixels = cache.pixels;
    cache.pixels = pixels;
    cache.image = image;
    cache.key = image_key;
    g_view->showFirebaseCover(CONFIG_SONORO_FRAME_TOKEN, slot + 1,
                              selection.title, selection.artist, &cache.image);
    g_cover_screen_visible = true;
    g_displayed_slot = slot;
    g_view_ready_slot = slot;
    bsp_display_unlock();
    if (previous_pixels) heap_caps_free(previous_pixels);
}

bool show_prepared_slot(int slot) {
    if (slot < 0 || slot >= static_cast<int>(g_slots.size()) || !g_view) return false;
    xSemaphoreTake(g_slots_mutex, portMAX_DELAY);
    const CoverSelection selection = g_slots[static_cast<size_t>(slot)];
    xSemaphoreGive(g_slots_mutex);

    if (!bsp_display_lock(pdMS_TO_TICKS(500))) return false;
    if (selection.kind == "station") {
        const std::string key = image_cache_key(selection);
        CoverCache& cache = g_cover_cache[static_cast<size_t>(slot)];
        if (!key.empty() && (cache.key != key || !cache.pixels)) {
            g_view->showFirebaseLoading(slot + 1, CONFIG_SONORO_FRAME_TOKEN);
            g_cover_screen_visible = false;
            g_displayed_slot = slot;
            bsp_display_unlock();

            uint8_t* pixels = nullptr;
            lv_image_dsc_t image{};
            const char* failure = nullptr;
            const std::string hash = frame_hash(CONFIG_SONORO_FRAME_TOKEN);
            if (read_selection_image(selection, hash, pixels, image, &failure) &&
                g_selected_slot.load() == slot) {
                if (cache.pixels) heap_caps_free(cache.pixels);
                cache.key = key;
                cache.pixels = pixels;
                cache.image = image;
                ESP_LOGI(TAG, "Logo de emisora del hueco %d cargado al seleccionarlo", slot + 1);
            } else {
                heap_caps_free(pixels);
                ESP_LOGW(TAG, "Logotipo de emisora del hueco %d no disponible: %s",
                         slot + 1, failure ? failure : "el slot cambió durante la descarga");
            }
            if (!bsp_display_lock(pdMS_TO_TICKS(500))) return false;
        }
        if (!key.empty() && cache.key == key && cache.pixels) {
            g_view->showFirebaseCover(CONFIG_SONORO_FRAME_TOKEN, slot + 1,
                selection.title, "Radio en directo", &cache.image, true);
            g_cover_screen_visible = true;
        } else {
            g_view->showFirebaseStatus(CONFIG_SONORO_FRAME_TOKEN,
                selection.radio_url.empty()
                    ? "La emisora no tiene una URL guardada."
                    : "Conectando con la emisora…", true);
            g_cover_screen_visible = false;
        }
    } else {
        const CoverCache& cache = g_cover_cache[static_cast<size_t>(slot)];
        if (!selection.image_key.empty() && cache.key == selection.image_key && cache.pixels) {
            g_view->showFirebaseCover(CONFIG_SONORO_FRAME_TOKEN, slot + 1,
                selection.title, selection.artist, &cache.image,
                !selection.audio_key.empty());
            g_cover_screen_visible = true;
        } else {
            if (!selection.audio_key.empty()) {
                g_view->showFirebaseLoading(slot + 1, CONFIG_SONORO_FRAME_TOKEN);
            }
            else g_view->showFirebaseStatus(CONFIG_SONORO_FRAME_TOKEN,
                "La portada del hueco " + std::to_string(slot + 1) +
                " no quedó disponible en memoria.", true);
            g_cover_screen_visible = false;
        }
    }
    g_displayed_slot = slot;
    g_view_ready_slot = slot;
    bsp_display_unlock();
    return true;
}

void preload_cover(int slot, const std::string& hash) {
    if (slot < 0 || slot >= static_cast<int>(g_slots.size())) return;
    const CoverSelection& selection = g_slots[static_cast<size_t>(slot)];
    const std::string key = image_cache_key(selection);
    if (key.empty()) return;
    CoverCache& cache = g_cover_cache[static_cast<size_t>(slot)];
    if (cache.key == key && cache.pixels) return;
    uint8_t* pixels = nullptr;
    lv_image_dsc_t image{};
    const char* failure = nullptr;
    if (!read_selection_image(selection, hash, pixels, image, &failure)) {
        ESP_LOGW(TAG, "No se pudo precargar la imagen del hueco %d: %s", slot + 1,
                 failure ? failure : "error de lectura");
        return;
    }
    uint8_t* previous = cache.pixels;
    cache.pixels = pixels;
    cache.image = image;
    cache.key = key;
    if (previous) heap_caps_free(previous);
    ESP_LOGI(TAG, "Imagen del hueco %d guardada en caché", slot + 1);
}

void preload_other_covers() {
    const std::string hash = frame_hash(CONFIG_SONORO_FRAME_TOKEN);
    const int selected = g_selected_slot.load();
    for (int slot = 0; slot < static_cast<int>(g_slots.size()); ++slot) {
        if (slot == selected) continue;
        preload_cover(slot, hash);
    }
}

bool same_slots(const std::array<CoverSelection, 3>& left,
                const std::array<CoverSelection, 3>& right) {
    for (size_t i = 0; i < left.size(); ++i) {
        if (left[i].kind != right[i].kind || left[i].title != right[i].title ||
            left[i].artist != right[i].artist || left[i].image_key != right[i].image_key ||
            left[i].audio_key != right[i].audio_key || left[i].radio_url != right[i].radio_url ||
            left[i].radio_image_url != right[i].radio_image_url ||
            left[i].radio_codec != right[i].radio_codec) {
            return false;
        }
    }
    return true;
}

void discard_obsolete_media_cache() {
    for (size_t slot = 0; slot < g_slots.size(); ++slot) {
        const CoverSelection selection = g_slots[slot];
        CoverCache& cover = g_cover_cache[slot];
        if (cover.pixels && cover.key != image_cache_key(selection)) {
            heap_caps_free(cover.pixels);
            cover = {};
        }

        xSemaphoreTake(g_audio_cache_mutex, portMAX_DELAY);
        AudioCache& audio = g_audio_cache[slot];
        uint8_t* old_data = nullptr;
        if (audio.key != selection.audio_key) {
            old_data = audio.data;
            audio = {};
        }
        xSemaphoreGive(g_audio_cache_mutex);
        if (old_data) heap_caps_free(old_data);
    }
}

size_t preload_audio_prefixes() {
    const std::string hash = frame_hash(CONFIG_SONORO_FRAME_TOKEN);
    size_t streaming_only_slots = 0;
    for (int slot = 0; slot < static_cast<int>(g_slots.size()); ++slot) {
        xSemaphoreTake(g_slots_mutex, portMAX_DELAY);
        const CoverSelection selection = g_slots[static_cast<size_t>(slot)];
        xSemaphoreGive(g_slots_mutex);
        if (selection.kind == "station") {
            if (!selection.radio_url.empty()) {
                ESP_LOGI(TAG, "URL de emisora del hueco %d guardada en memoria", slot + 1);
            }
            continue;
        }
        if (selection.audio_key.empty()) continue;

        xSemaphoreTake(g_audio_cache_mutex, portMAX_DELAY);
        AudioCache& cache = g_audio_cache[static_cast<size_t>(slot)];
        const bool already_cached = cache.key == selection.audio_key && cache.data && cache.size;
        uint8_t* obsolete = nullptr;
        if (!already_cached && cache.key != selection.audio_key) {
            obsolete = cache.data;
            cache = {};
        }
        xSemaphoreGive(g_audio_cache_mutex);
        if (obsolete) heap_caps_free(obsolete);
        if (already_cached) {
            ESP_LOGI(TAG, "Prefijo MP3 del hueco %d ya está en memoria", slot + 1);
            continue;
        }

        uint8_t* data = nullptr;
        size_t size = 0;
        bool prefetched = false;
        {
            NetworkGuard network_guard;
            prefetched = network_guard && sonoro::prefetch_storage_mp3(
                CONFIG_SONORO_FIREBASE_STORAGE_BUCKET, selection.audio_key, hash, slot,
                g_audio_requested_slot, data, size);
        }
        if (!prefetched) {
            ++streaming_only_slots;
            ESP_LOGW(TAG, "No se pudo preparar el prefijo MP3 del hueco %d; se usará streaming",
                     slot + 1);
            continue;
        }

        xSemaphoreTake(g_audio_cache_mutex, portMAX_DELAY);
        cache.key = selection.audio_key;
        cache.data = data;
        cache.size = size;
        xSemaphoreGive(g_audio_cache_mutex);
        ESP_LOGI(TAG, "Prefijo MP3 del hueco %d preparado (%u bytes)", slot + 1,
                 static_cast<unsigned>(size));
    }
    return streaming_only_slots;
}

void firebase_task(void*) {
    bool have_snapshot = false;
    uint32_t retry_seconds = 5;
    while (true) {
        xEventGroupWaitBits(g_events, WIFI_READY, pdFALSE, pdTRUE, portMAX_DELAY);
        // Do not compete with Storage playback for TLS/heap, especially when a
        // poll deadline expires while a song is already playing.
        while (g_audio_requested_slot.load() != -1) vTaskDelay(pdMS_TO_TICKS(100));
        std::string status;
        std::array<CoverSelection, 3> slots{};
        const bool connected = read_rtdb(slots, status);
        if (!connected) {
            if (!have_snapshot) {
                ESP_LOGW(TAG, "RTDB aún no disponible; se mantiene la portada decorativa: %s", status.c_str());
                show_idle(true);
            }
            else ESP_LOGW(TAG, "RTDB temporalmente no disponible; se conserva la última selección cargada");
        } else {
            const std::string hash = frame_hash(CONFIG_SONORO_FRAME_TOKEN);
            std::string home_image_key;
            if (!hash.empty() && read_home_image_key(hash, home_image_key)) {
                update_home_image(home_image_key, hash);
            }
            std::array<CoverSelection, 3> current_slots{};
            xSemaphoreTake(g_slots_mutex, portMAX_DELAY);
            current_slots = g_slots;
            xSemaphoreGive(g_slots_mutex);

            const bool initial_snapshot = !have_snapshot;
            const bool changed = initial_snapshot || !same_slots(current_slots, slots);
            have_snapshot = true;
            retry_seconds = 5;
            if (changed) {
                // Gate button events for the short interval in which this new
                // snapshot and all of its local media are being prepared.
                xSemaphoreTake(g_slots_mutex, portMAX_DELAY);
                xEventGroupClearBits(g_events, SLOTS_READY);
                xSemaphoreGive(g_slots_mutex);
                while (g_audio_requested_slot.load() != -1) vTaskDelay(pdMS_TO_TICKS(100));

                ESP_LOGI(TAG, "RTDB cambió; preparando datos, portadas y prefijos de audio");
                bool has_published_selection = false;
                xSemaphoreTake(g_slots_mutex, portMAX_DELAY);
                g_slots = std::move(slots);
                g_rtdb_status = status;
                has_published_selection = std::any_of(g_slots.begin(), g_slots.end(),
                    [](const CoverSelection& slot) { return !slot.title.empty(); });
                int selected = g_selected_slot.load();
                if (selected >= static_cast<int>(g_slots.size()) ||
                    (selected >= 0 && g_slots[static_cast<size_t>(selected)].title.empty())) {
                    selected = -1;
                    g_selected_slot.store(selected);
                }
                xSemaphoreGive(g_slots_mutex);

                if (selected < 0 && initial_snapshot) show_idle(true);
                else if (selected < 0) show_idle(true);
                else show_selected_slot();
                discard_obsolete_media_cache();
                preload_other_covers();
                const size_t streaming_only_slots = preload_audio_prefixes();
                xEventGroupSetBits(g_events, SLOTS_READY);
                if (selected < 0) {
                    set_initial_data_loading(false);
                }
                if (initial_snapshot && !has_published_selection) {
                    show_music_qr(false);
                }
                ESP_LOGI(TAG, "Preparación local terminada; huecos habilitados (%u en streaming sin prefijo)",
                         static_cast<unsigned>(streaming_only_slots));
            } else {
                ESP_LOGI(TAG, "RTDB sin cambios; se conservan metadatos y medios en memoria");
            }
        }

        const uint32_t delay_seconds = connected ? 30 : retry_seconds;
        if (!connected && retry_seconds < 30) retry_seconds = std::min<uint32_t>(retry_seconds * 2, 30);
        vTaskDelay(pdMS_TO_TICKS(delay_seconds * 1000));
    }
}

void render_health_task(void*) {
    static constexpr char HEALTH_URL[] = "https://cuadro-sonoro.onrender.com/health";
    while (true) {
        xEventGroupWaitBits(g_events, RENDER_HEALTH_PING, pdTRUE, pdFALSE, portMAX_DELAY);
        if (!(xEventGroupGetBits(g_events) & WIFI_READY)) continue;

        // Do not compete with the audio stream for TLS memory. Showing the QR
        // stays immediate; this task can wait until playback releases the lock.
        while (g_audio_requested_slot.load() != -1) vTaskDelay(pdMS_TO_TICKS(100));
        NetworkGuard network_guard;
        if (!network_guard) continue;
        if (g_audio_requested_slot.load() != -1) {
            xEventGroupSetBits(g_events, RENDER_HEALTH_PING);
            vTaskDelay(pdMS_TO_TICKS(100));
            continue;
        }

        esp_http_client_config_t config{};
        config.url = HEALTH_URL;
        config.timeout_ms = 5000;
        config.crt_bundle_attach = esp_crt_bundle_attach;
        config.buffer_size = 1024;
        esp_http_client_handle_t client = esp_http_client_init(&config);
        if (!client) {
            ESP_LOGW(TAG, "No se pudo iniciar GET /health de Render");
            continue;
        }
        ESP_LOGI(TAG, "Enviando GET /health a Render para precalentar la API");
        const esp_err_t result = esp_http_client_perform(client);
        const int status = esp_http_client_get_status_code(client);
        esp_http_client_cleanup(client);
        if (result == ESP_OK && status == 200) {
            ESP_LOGI(TAG, "Render respondió a GET /health");
        } else {
            ESP_LOGW(TAG, "GET /health de Render falló: %s, HTTP %d",
                     esp_err_to_name(result), status);
        }
    }
}

void audio_task(void*) {
    while (true) {
        xEventGroupWaitBits(g_events, AUDIO_REQUEST, pdTRUE, pdTRUE, portMAX_DELAY);
        const int slot = g_audio_requested_slot.load();
        const uint32_t playback_generation = g_audio_request_generation.load();
        ESP_LOGI(TAG, "Tarea de audio activada: hueco=%d, generación=%u", slot + 1,
                 static_cast<unsigned>(playback_generation));
        if (slot < 0 || slot >= static_cast<int>(g_slots.size()) ||
            !(xEventGroupGetBits(g_events) & SLOTS_READY)) continue;
        xSemaphoreTake(g_slots_mutex, portMAX_DELAY);
        const CoverSelection selection = g_slots[static_cast<size_t>(slot)];
        xSemaphoreGive(g_slots_mutex);
        const bool is_station = selection.kind == "station";
        if ((!is_station && selection.audio_key.empty()) ||
            (is_station && selection.radio_url.empty())) {
            ESP_LOGW(TAG, "El hueco %d no tiene %s reproducible (falta URL/MP3)", slot + 1,
                     is_station ? "URL de emisora" : "canción MP3");
            if (g_audio_request_generation.load() == playback_generation) {
                int expected = slot;
                g_audio_requested_slot.compare_exchange_strong(expected, -1);
            }
            continue;
        }
        const TickType_t view_wait_start = xTaskGetTickCount();
        while (g_audio_requested_slot.load() == slot &&
               g_audio_request_generation.load() == playback_generation &&
               g_view_ready_slot.load() != slot) {
            if (xTaskGetTickCount() - view_wait_start >= pdMS_TO_TICKS(5000)) {
                ESP_LOGE(TAG, "La vista del hueco %d no quedó lista en 5 s", slot + 1);
                show_firebase("No se pudo preparar la pantalla. Vuelve a pulsar el hueco.", true);
                int expected = slot;
                g_audio_requested_slot.compare_exchange_strong(expected, -1);
                break;
            }
            vTaskDelay(pdMS_TO_TICKS(20));
        }
        if (g_audio_requested_slot.load() != slot ||
            g_audio_request_generation.load() != playback_generation) continue;
        ESP_LOGI(TAG, "Vista lista para el hueco %d; preparando fuente de audio", slot + 1);
        const std::string hash = frame_hash(CONFIG_SONORO_FRAME_TOKEN);
        uint8_t* prefix = nullptr;
        size_t prefix_size = 0;
        if (!is_station) {
            xSemaphoreTake(g_audio_cache_mutex, portMAX_DELAY);
            const AudioCache& cached = g_audio_cache[static_cast<size_t>(slot)];
            if (cached.key == selection.audio_key && cached.data && cached.size) {
                prefix = static_cast<uint8_t*>(heap_caps_malloc(cached.size,
                    MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
                if (prefix) {
                    std::memcpy(prefix, cached.data, cached.size);
                    prefix_size = cached.size;
                }
            }
            xSemaphoreGive(g_audio_cache_mutex);
        }
        if (prefix_size) {
            ESP_LOGI(TAG, "Hueco %d: prefijo de audio listo (%u bytes)", slot + 1,
                     static_cast<unsigned>(prefix_size));
        } else if (is_station) {
            ESP_LOGI(TAG, "Hueco %d: iniciando radio en directo (códec %s)", slot + 1,
                     selection.radio_codec.empty() ? "MP3 por defecto" : selection.radio_codec.c_str());
        } else {
            ESP_LOGI(TAG, "Hueco %d: sin prefijo precargado; inicia streaming completo", slot + 1);
        }
        NetworkGuard network_guard(pdMS_TO_TICKS(10000));
        if (!network_guard) {
            ESP_LOGE(TAG, "La red siguió ocupada durante 10 s al iniciar el hueco %d", slot + 1);
            update_audio_indicator(slot, "No se pudo reservar la conexión. Vuelve a pulsar.");
            if (g_audio_request_generation.load() == playback_generation) {
                int expected = slot;
                g_audio_requested_slot.compare_exchange_strong(expected, -1);
            }
            continue;
        }
        ESP_LOGI(TAG, "Iniciando %s del hueco %d",
                 is_station ? "stream de radio" : "MP3 de Storage", slot + 1);
        AudioStartedContext callback_context{slot, playback_generation};
        const sonoro::PlaybackResult result = is_station
            ? sonoro::play_radio_stream(selection.radio_url, selection.radio_codec, slot,
                g_audio_requested_slot, g_audio_request_generation, playback_generation,
                audio_started_callback, &callback_context)
            : sonoro::play_storage_mp3(CONFIG_SONORO_FIREBASE_STORAGE_BUCKET,
                selection.audio_key, hash, slot, g_audio_requested_slot,
                g_audio_request_generation, playback_generation, prefix, prefix_size,
                audio_started_callback, &callback_context);
        if (prefix) heap_caps_free(prefix);
        ESP_LOGI(TAG, "Reproductor del hueco %d finalizó con resultado %d",
                 slot + 1, static_cast<int>(result));
        if (result == sonoro::PlaybackResult::Failed &&
            g_audio_request_generation.load() == playback_generation) {
            update_audio_indicator(slot, is_station
                ? "No se pudo conectar o decodificar la emisora. Revisa su códec/URL."
                : "No se pudo cargar el audio. Vuelve a pulsar el hueco.");
            ESP_LOGW(TAG, "No se pudo reproducir el hueco %d", slot + 1);
        }
        const bool returned_home = result == sonoro::PlaybackResult::Completed &&
            !is_station && finish_song_on_home(slot, playback_generation);
        if (!returned_home && g_audio_request_generation.load() == playback_generation) {
            int expected = slot;
            g_audio_requested_slot.compare_exchange_strong(expected, -1);
        }
    }
}

void request_slot_playback(int slot) {
    if (slot < 0 || slot >= static_cast<int>(g_slots.size()) ||
        !(xEventGroupGetBits(g_events) & SLOTS_READY)) return;
    xSemaphoreTake(g_slots_mutex, portMAX_DELAY);
    if (!(xEventGroupGetBits(g_events) & SLOTS_READY)) {
        xSemaphoreGive(g_slots_mutex);
        return;
    }
    const bool slot_empty = g_slots[static_cast<size_t>(slot)].title.empty();
    if (slot_empty) {
        xSemaphoreGive(g_slots_mutex);
        show_empty_slot_qr();
        return;
    }
    const int current = g_audio_requested_slot.load();
    if (current == slot) {
        g_audio_requested_slot.store(-1);
        g_audio_request_generation.fetch_add(1);
    } else {
        g_audio_requested_slot.store(slot);
        g_audio_request_generation.fetch_add(1);
        g_selected_slot.store(slot);
        g_view_ready_slot.store(-1);
    }
    xSemaphoreGive(g_slots_mutex);
    if (current == slot) {
        show_idle();
        ESP_LOGI(TAG, "Parada solicitada para el hueco %d", slot + 1);
    } else {
        if (!show_prepared_slot(slot)) {
            int expected = slot;
            g_audio_requested_slot.compare_exchange_strong(expected, -1);
            ESP_LOGE(TAG, "No se pudo mostrar el hueco preparado %d", slot + 1);
            return;
        }
        ESP_LOGI(TAG, "Reproducción solicitada para el hueco %d", slot + 1);
    }
    xEventGroupSetBits(g_events, AUDIO_REQUEST);
}

struct ButtonDebouncer {
    bool candidate = false;
    bool stable = false;
    TickType_t changed_at = 0;
};

bool pressed_edge(bool raw_pressed, ButtonDebouncer& button, TickType_t now) {
    if (raw_pressed != button.candidate) {
        button.candidate = raw_pressed;
        button.changed_at = now;
    }
    if (button.candidate != button.stable &&
        now - button.changed_at >= pdMS_TO_TICKS(40)) {
        button.stable = button.candidate;
        return true;
    }
    return false;
}

bool erase_wifi_configuration() {
    nvs_handle_t handle;
    if (nvs_open(NVS_NAMESPACE, NVS_READWRITE, &handle) != ESP_OK) return false;
    esp_err_t result = nvs_erase_all(handle);
    if (result == ESP_OK) result = nvs_commit(handle);
    nvs_close(handle);
    return result == ESP_OK;
}

void button_task(void* expander_arg) {
    const auto expander = static_cast<esp_io_expander_handle_t>(expander_arg);
    gpio_config_t boot_config{};
    boot_config.pin_bit_mask = 1ULL << GPIO_NUM_0;
    boot_config.mode = GPIO_MODE_INPUT;
    boot_config.pull_up_en = GPIO_PULLUP_ENABLE;
    boot_config.pull_down_en = GPIO_PULLDOWN_DISABLE;
    boot_config.intr_type = GPIO_INTR_DISABLE;
    const bool boot_ready = gpio_config(&boot_config) == ESP_OK;
    const bool pwr_ready = expander &&
        esp_io_expander_set_dir(expander, PWR_BUTTON_PIN, IO_EXPANDER_INPUT) == ESP_OK;
    if (!boot_ready) ESP_LOGW(TAG, "No se pudo preparar BOOT para selección de hueco");
    if (!pwr_ready) ESP_LOGW(TAG, "No se pudo preparar PWR para selección de hueco");
    ESP_LOGI(TAG, "Botones provisionales: BOOT=hueco 1 (mantener 2 s para QR); PWR=hueco 2; BOOT+PWR 5 s restablece solo Wi-Fi");

    ButtonDebouncer boot{};
    ButtonDebouncer pwr{};
    TickType_t boot_pressed_at = 0;
    bool boot_qr_shown = false;
    bool boot_pressed_while_qr = false;
    TickType_t wifi_reset_pressed_at = 0;
    bool wifi_reset_tracking = false;
    bool wifi_reset_block_until_release = false;
    while (true) {
        const TickType_t now = xTaskGetTickCount();
        const bool boot_pressed = boot_ready && gpio_get_level(GPIO_NUM_0) == 0;
        uint32_t pwr_levels = 0;
        const bool pwr_pressed = pwr_ready &&
            esp_io_expander_get_level(expander, PWR_BUTTON_PIN, &pwr_levels) == ESP_OK &&
            (pwr_levels & PWR_BUTTON_PIN) != 0;
        const bool boot_edge = pressed_edge(boot_pressed, boot, now);
        const bool pwr_edge = pressed_edge(pwr_pressed, pwr, now);
        const bool reset_chord = boot.stable && pwr.stable;
        if (boot_edge && boot.stable) {
            boot_pressed_at = now;
            boot_qr_shown = false;
            boot_pressed_while_qr = music_qr_visible();
        }

        if (wifi_reset_block_until_release) {
            if (!boot.stable && !pwr.stable) {
                wifi_reset_block_until_release = false;
                boot_qr_shown = false;
                boot_pressed_while_qr = false;
            }
            vTaskDelay(pdMS_TO_TICKS(20));
            continue;
        }

        if (reset_chord) {
            if (!wifi_reset_tracking) {
                wifi_reset_tracking = true;
                wifi_reset_pressed_at = now;
                boot_qr_shown = true;
                boot_pressed_while_qr = true;
                ESP_LOGI(TAG, "Restablecimiento Wi-Fi: mantén BOOT+PWR 5 s; suelta cualquiera para cancelar");
            }
            if (now - wifi_reset_pressed_at >= WIFI_RESET_HOLD_TIME) {
                wifi_reset_tracking = false;
                wifi_reset_block_until_release = true;
                if (erase_wifi_configuration()) {
                    ESP_LOGI(TAG, "Configuración Wi-Fi local borrada; reiniciando al asistente");
                    esp_restart();
                } else {
                    ESP_LOGE(TAG, "No se pudo borrar la configuración Wi-Fi local");
                }
            }
            vTaskDelay(pdMS_TO_TICKS(20));
            continue;
        }

        if (wifi_reset_tracking) {
            wifi_reset_tracking = false;
            wifi_reset_block_until_release = true;
            ESP_LOGI(TAG, "Restablecimiento Wi-Fi cancelado");
            vTaskDelay(pdMS_TO_TICKS(20));
            continue;
        }

        if (xEventGroupGetBits(g_events) & WIFI_READY) {
            if (boot.stable && !boot_qr_shown && !boot_pressed_while_qr &&
                now - boot_pressed_at >= BOOT_QR_HOLD_TIME) {
                show_music_qr();
                boot_qr_shown = true;
            }
            if (boot_edge && !boot.stable) {
                if (!boot_qr_shown) {
                    if (xEventGroupGetBits(g_events) & SLOTS_READY) request_slot_playback(0);
                }
                boot_qr_shown = false;
                boot_pressed_while_qr = false;
            }
            if (pwr_edge && !pwr.stable) {
                if (xEventGroupGetBits(g_events) & SLOTS_READY) request_slot_playback(1);
            }
        }
        vTaskDelay(pdMS_TO_TICKS(20));
    }
}

bool persist_candidate() {
    nvs_handle_t handle;
    if (nvs_open(NVS_NAMESPACE, NVS_READWRITE, &handle) != ESP_OK) return false;
    esp_err_t result = nvs_set_str(handle, NVS_WIFI_SSID, g_candidate_ssid.data());
    if (result == ESP_OK) result = nvs_set_str(handle, NVS_WIFI_PASS, g_candidate_password.data());
    if (result == ESP_OK) result = nvs_commit(handle);
    nvs_close(handle);
    if (result != ESP_OK) return false;
    g_ssid = g_candidate_ssid;
    g_password = g_candidate_password;
    g_has_saved_wifi = true;
    g_candidate_ssid.fill('\0');
    g_candidate_password.fill('\0');
    g_provisioning = false;
    return true;
}

void wifi_event(void*, esp_event_base_t base, int32_t id, void*) {
    if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
        xEventGroupClearBits(g_events, WIFI_READY);
        if (g_provisioning && ++g_disconnect_count >= 5) {
            g_provisioning = false;
            g_candidate_ssid.fill('\0');
            g_candidate_password.fill('\0');
            show_wifi_setup("No se conectó. Comprueba la contraseña y vuelve a intentarlo.");
        } else if (g_has_saved_wifi) {
            esp_wifi_connect();
        }
        return;
    }
    if (base != IP_EVENT || id != IP_EVENT_STA_GOT_IP) return;
    g_disconnect_count = 0;
    bool completed_provisioning = false;
    if (g_provisioning) {
        if (persist_candidate()) {
            stop_portal();
            esp_wifi_set_mode(WIFI_MODE_STA);
            completed_provisioning = true;
        } else {
            g_provisioning = false;
            g_candidate_ssid.fill('\0');
            g_candidate_password.fill('\0');
            show_firebase("Wi-Fi conectado; no se pudieron guardar las credenciales en el dispositivo.", false);
        }
    }
    xEventGroupSetBits(g_events, WIFI_READY);
    if (completed_provisioning) show_idle(true);
    ESP_LOGI(TAG, "Wi-Fi listo; consultando RTDB por HTTPS");
}

bool initialize_wifi() {
    const esp_err_t nvs_result = nvs_flash_init();
    if (nvs_result != ESP_OK && nvs_result != ESP_ERR_INVALID_STATE) return false;
    const esp_err_t netif_result = esp_netif_init();
    if (netif_result != ESP_OK && netif_result != ESP_ERR_INVALID_STATE) return false;
    const esp_err_t loop_result = esp_event_loop_create_default();
    if (loop_result != ESP_OK && loop_result != ESP_ERR_INVALID_STATE) return false;
    wifi_init_config_t wifi_config = WIFI_INIT_CONFIG_DEFAULT();
    if (esp_wifi_init(&wifi_config) != ESP_OK) return false;
    esp_wifi_set_storage(WIFI_STORAGE_RAM);
    esp_netif_create_default_wifi_sta();
    if (esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, wifi_event, nullptr) != ESP_OK ||
        esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, wifi_event, nullptr) != ESP_OK) return false;
    return true;
}
}

void sonoro_network_start(sonoro::View* view) {
    g_view = view;
    g_events = xEventGroupCreate();
    g_slots_mutex = xSemaphoreCreateMutex();
    g_audio_cache_mutex = xSemaphoreCreateMutex();
    g_network_mutex = xSemaphoreCreateMutex();
    if (!g_events || !g_slots_mutex || !g_audio_cache_mutex || !g_network_mutex || !initialize_wifi()) {
        show_firebase("No se pudo iniciar el gestor Wi-Fi.", false);
        return;
    }
    // This worker parses RTDB and decodes up to two remote images while
    // preparing media; stb_image needs substantially more stack than RTDB alone.
    if (xTaskCreate(firebase_task, "sonoro_firebase", 24576, nullptr, 4, nullptr) != pdPASS) {
        show_firebase("No se pudo iniciar la consulta de RTDB.", false);
        return;
    }
    if (xTaskCreate(audio_task, "sonoro_audio", 12288, nullptr, 4, nullptr) != pdPASS) {
        show_firebase("No se pudo iniciar el reproductor de audio.", false);
        return;
    }
    if (xTaskCreate(render_health_task, "sonoro_health", 4096, nullptr, 2, nullptr) != pdPASS) {
        ESP_LOGW(TAG, "No se pudo iniciar el precalentamiento de Render desde el QR");
    }
    esp_io_expander_handle_t expander = bsp_io_expander_init();
    // Selecting a station may perform DNS, HTTPS and PNG/JPEG decode when its
    // favicon was not cached during startup, so this input task needs more stack.
    if (xTaskCreate(button_task, "sonoro_buttons", 12288, expander, 3, nullptr) != pdPASS) {
        ESP_LOGW(TAG, "No se pudo iniciar la selección provisional con botones integrados");
    }
    if (!load_credentials()) {
        start_setup_ap();
        return;
    }
    wifi_config_t station{};
    std::memcpy(station.sta.ssid, g_ssid.data(), std::strlen(g_ssid.data()));
    std::memcpy(station.sta.password, g_password.data(), std::strlen(g_password.data()));
    station.sta.threshold.authmode = WIFI_AUTH_OPEN;
    esp_err_t result = esp_wifi_set_mode(WIFI_MODE_STA);
    if (result == ESP_OK) result = esp_wifi_set_config(WIFI_IF_STA, &station);
    if (result == ESP_OK) result = esp_wifi_start();
    if (result != ESP_OK) {
        show_firebase("No se pudo iniciar Wi-Fi.", false);
        return;
    }
    esp_wifi_connect();
}
