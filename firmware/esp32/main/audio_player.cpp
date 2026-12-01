#include "audio_player.hpp"

#include "bsp/esp32_s3_touch_lcd_4b.h"
#include "esp_audio_dec_default.h"
#include "esp_audio_simple_dec.h"
#include "esp_audio_simple_dec_default.h"
#include "decoder/impl/esp_aac_dec.h"
#include "esp_crt_bundle.h"
#include "esp_http_client.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "freertos/stream_buffer.h"
#include "freertos/task.h"
#include "lwip/inet.h"
#include "lwip/netdb.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <cstring>
#include <strings.h>
#include <vector>

namespace sonoro {
namespace {
constexpr char TAG[] = "sonoro_audio";
constexpr size_t MAX_MP3_BYTES = 20U * 1024U * 1024U;
constexpr size_t MAX_PENDING_BYTES = 64U * 1024U;
constexpr size_t PREFETCH_BYTES = 64U * 1024U;
constexpr size_t STREAM_BUFFER_BYTES = 128U * 1024U;
constexpr size_t STREAM_CHUNK_BYTES = 4096U;
constexpr size_t RADIO_PRIME_BYTES = 32U * 1024U;
constexpr size_t INITIAL_PCM_BYTES = 16U * 1024U;
constexpr TickType_t FIRST_PCM_TIMEOUT = pdMS_TO_TICKS(30000);
constexpr int INITIAL_VOLUME_PERCENT = 70;

esp_codec_dev_handle_t speaker = nullptr;
bool decoders_registered = false;

std::string encode_path(const std::string& value) {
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

bool valid_audio_key(const std::string& key, const std::string& hash) {
    const std::string prefix = "private/frames/" + hash + "/";
    return !hash.empty() && key.rfind(prefix, 0) == 0 && key.size() > prefix.size() + 4 &&
           key.compare(key.size() - 4, 4, ".mp3") == 0;
}

bool public_ipv4(uint32_t address) {
    const uint32_t ip = ntohl(address);
    const uint8_t a = static_cast<uint8_t>(ip >> 24);
    const uint8_t b = static_cast<uint8_t>(ip >> 16);
    return a != 0 && a != 10 && a != 127 && a < 224 &&
           !(a == 100 && b >= 64 && b <= 127) && !(a == 169 && b == 254) &&
           !(a == 172 && b >= 16 && b <= 31) && !(a == 192 && b == 168) &&
           !(a == 198 && (b == 18 || b == 19));
}

bool safe_public_https_url(const std::string& url) {
    if (url.rfind("https://", 0) != 0 || url.size() > 1000 ||
        url.find_first_of(" \t\r\n#") != std::string::npos) return false;
    const size_t start = 8;
    const size_t end = url.find_first_of("/?", start);
    const std::string authority = url.substr(start,
        (end == std::string::npos ? url.size() : end) - start);
    if (authority.empty() || authority.find('@') != std::string::npos) return false;
    const size_t port = authority.find(':');
    const std::string host = authority.substr(0, port);
    if (host.empty() || host.find('[') != std::string::npos) return false;
    addrinfo hints{};
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    addrinfo* addresses = nullptr;
    if (getaddrinfo(host.c_str(), nullptr, &hints, &addresses) != 0 || !addresses) return false;
    bool has_public = false;
    bool only_public = true;
    for (addrinfo* item = addresses; item; item = item->ai_next) {
        if (item->ai_family != AF_INET || !item->ai_addr) continue;
        const auto* ipv4 = reinterpret_cast<const sockaddr_in*>(item->ai_addr);
        const bool is_public = public_ipv4(ipv4->sin_addr.s_addr);
        has_public = has_public || is_public;
        only_public = only_public && is_public;
    }
    freeaddrinfo(addresses);
    return has_public && only_public;
}

bool ensure_speaker() {
    if (speaker) return true;
    speaker = bsp_audio_codec_speaker_init();
    if (!speaker) {
        ESP_LOGE(TAG, "No se pudo inicializar el códec de altavoz ES8311");
        return false;
    }
    bsp_audio_poweramp_enable(false);
    return true;
}

struct StreamContext {
    int slot = -1;
    const std::atomic<int>* requested_slot = nullptr;
    const std::atomic<uint32_t>* request_generation = nullptr;
    uint32_t playback_generation = 0;
    bool live_stream = false;
    std::atomic<bool>* radio_output_ready = nullptr;
    esp_audio_simple_dec_handle_t decoder = nullptr;
    StreamBufferHandle_t input = nullptr;
    StaticStreamBuffer_t* input_control = nullptr;
    uint8_t* input_storage = nullptr;
    esp_codec_dev_sample_info_t audio_format{};
    bool codec_open = false;
    bool saw_audio = false;
    bool failed = false;
    size_t downloaded = 0;
    uint8_t* pcm = nullptr;
    size_t pcm_capacity = INITIAL_PCM_BYTES;
    std::vector<uint8_t> pending;
    PlaybackStartedCallback started_callback = nullptr;
    void* callback_context = nullptr;
};

struct DownloadContext {
    StreamBufferHandle_t input = nullptr;
    const std::atomic<int>* requested_slot = nullptr;
    const std::atomic<uint32_t>* request_generation = nullptr;
    uint32_t playback_generation = 0;
    int slot = -1;
    int expected_status = 200;
    bool live_stream = false;
    bool priming_phase = false;
    std::atomic<bool> priming_complete{false};
    std::atomic<bool> output_ready{false};
    std::atomic<bool> abort{false};
    size_t priming_audio_bytes = 0;
    size_t icy_meta_interval = 0;
    size_t icy_audio_remaining = 0;
    size_t icy_metadata_remaining = 0;
    bool redirect_location_seen = false;
    std::string redirect_url;
    std::atomic<bool> done{false};
    std::atomic<bool> failed{false};
    std::atomic<int> status{0};
    std::atomic<int> error{ESP_OK};
    size_t downloaded = 0;
    std::string url;
    std::string range;
};

bool request_is_active(const std::atomic<int>* requested_slot,
                       const std::atomic<uint32_t>* request_generation,
                       int slot, uint32_t generation) {
    return requested_slot && request_generation && requested_slot->load() == slot &&
           request_generation->load() == generation;
}

void destroy_input_buffer(StreamContext& context) {
    if (context.input) vStreamBufferDelete(context.input);
    context.input = nullptr;
    heap_caps_free(context.input_control);
    heap_caps_free(context.input_storage);
    context.input_control = nullptr;
    context.input_storage = nullptr;
}

bool open_output(StreamContext& context, const esp_audio_simple_dec_info_t& info) {
    if (context.codec_open) return true;
    if (!info.sample_rate || info.bits_per_sample != 16 || (info.channel != 1 && info.channel != 2)) {
        ESP_LOGE(TAG, "Formato MP3 no compatible: %u Hz, %u bits, %u canales",
                 static_cast<unsigned>(info.sample_rate), info.bits_per_sample, info.channel);
        return false;
    }
    context.audio_format = {};
    context.audio_format.sample_rate = info.sample_rate;
    context.audio_format.bits_per_sample = info.bits_per_sample;
    context.audio_format.channel = info.channel;
    context.audio_format.mclk_multiple = 0;
    if (esp_codec_dev_set_out_vol(speaker, INITIAL_VOLUME_PERCENT) != ESP_CODEC_DEV_OK ||
        esp_codec_dev_open(speaker, &context.audio_format) != ESP_CODEC_DEV_OK) {
        ESP_LOGE(TAG, "No se pudo abrir la salida de audio");
        return false;
    }
    if (bsp_audio_poweramp_enable(true) != ESP_OK) {
        esp_codec_dev_close(speaker);
        ESP_LOGE(TAG, "No se pudo habilitar el amplificador del altavoz");
        return false;
    }
    context.codec_open = true;
    ESP_LOGI(TAG, "Códec listo: %u Hz, %u canales, volumen inicial %d%%",
             static_cast<unsigned>(info.sample_rate), info.channel, INITIAL_VOLUME_PERCENT);
    return true;
}

bool write_pcm(StreamContext& context, const esp_audio_simple_dec_out_t& frame) {
    if (frame.decoded_size == 0) return true;
    if (!context.codec_open) {
        esp_audio_simple_dec_info_t info{};
        if (esp_audio_simple_dec_get_info(context.decoder, &info) != ESP_AUDIO_ERR_OK ||
            !open_output(context, info)) return false;
    }
    if (frame.decoded_size > static_cast<uint32_t>(INT32_MAX)) return false;
    const int result = esp_codec_dev_write(speaker, frame.buffer, static_cast<int>(frame.decoded_size));
    if (result != ESP_CODEC_DEV_OK) {
        ESP_LOGE(TAG, "Error al enviar PCM al códec: %d", result);
        return false;
    }
    const bool first_audio_frame = !context.saw_audio;
    if (first_audio_frame) {
        ESP_LOGI(TAG, "Primer bloque PCM enviado al códec del hueco %d (%u bytes)",
                 context.slot + 1, static_cast<unsigned>(frame.decoded_size));
    }
    context.saw_audio = true;
    if (context.live_stream && context.radio_output_ready) {
        context.radio_output_ready->store(true, std::memory_order_release);
    }
    if (first_audio_frame && context.started_callback) {
        context.started_callback(context.callback_context);
    }
    return true;
}

esp_err_t decode_chunk(StreamContext& context, const uint8_t* data, size_t size) {
    if (!request_is_active(context.requested_slot, context.request_generation,
                           context.slot, context.playback_generation)) return ESP_FAIL;
    if ((!context.live_stream && context.downloaded + size > MAX_MP3_BYTES) ||
        context.pending.size() + size > MAX_PENDING_BYTES) {
        context.failed = true;
        ESP_LOGE(TAG, "El flujo de audio supera los límites del decodificador");
        return ESP_FAIL;
    }
    if (!context.live_stream) context.downloaded += size;
    context.pending.insert(context.pending.end(), data, data + size);

    size_t consumed_total = 0;
    while (consumed_total < context.pending.size()) {
        if (!request_is_active(context.requested_slot, context.request_generation,
                               context.slot, context.playback_generation)) return ESP_FAIL;
        esp_audio_simple_dec_raw_t raw{};
        raw.buffer = context.pending.data() + consumed_total;
        raw.len = static_cast<uint32_t>(context.pending.size() - consumed_total);
        esp_audio_simple_dec_out_t decoded{};
        decoded.buffer = context.pcm;
        decoded.len = static_cast<uint32_t>(context.pcm_capacity);

        const esp_audio_err_t result = esp_audio_simple_dec_process(context.decoder, &raw, &decoded);
        if (result == ESP_AUDIO_ERR_BUFF_NOT_ENOUGH) {
            if (decoded.needed_size <= context.pcm_capacity || decoded.needed_size > 128U * 1024U) {
                context.failed = true;
                return ESP_FAIL;
            }
            uint8_t* larger = static_cast<uint8_t*>(std::realloc(context.pcm, decoded.needed_size));
            if (!larger) {
                context.failed = true;
                return ESP_ERR_NO_MEM;
            }
            context.pcm = larger;
            context.pcm_capacity = decoded.needed_size;
            continue;
        }
        if (result == ESP_AUDIO_ERR_DATA_LACK) break;
        if (result != ESP_AUDIO_ERR_OK) {
            context.failed = true;
            ESP_LOGE(TAG, "No se pudo decodificar el MP3: %d", result);
            return ESP_FAIL;
        }
        if (!write_pcm(context, decoded)) {
            context.failed = true;
            return ESP_FAIL;
        }
        if (raw.consumed > raw.len) {
            context.failed = true;
            ESP_LOGE(TAG, "El decodificador reportó más bytes consumidos que los disponibles");
            return ESP_FAIL;
        }
        if (raw.consumed == 0) break;
        consumed_total += raw.consumed;
    }
    if (consumed_total) {
        context.pending.erase(context.pending.begin(), context.pending.begin() + consumed_total);
    }
    if (context.pending.size() > MAX_PENDING_BYTES) {
        context.failed = true;
        return ESP_FAIL;
    }
    return ESP_OK;
}

esp_err_t http_event(esp_http_client_event_t* event) {
    auto* context = static_cast<DownloadContext*>(event->user_data);
    if (event->event_id == HTTP_EVENT_ON_HEADER && event->header_key && event->header_value) {
        if (strcasecmp(event->header_key, "Location") == 0) {
            context->redirect_url = event->header_value;
            context->redirect_location_seen = true;
        } else if (context->live_stream && strcasecmp(event->header_key, "icy-metaint") == 0) {
            char* end = nullptr;
            const unsigned long interval = std::strtoul(event->header_value, &end, 10);
            if (end != event->header_value && interval > 0 && interval <= 1024U * 1024U) {
                context->icy_meta_interval = static_cast<size_t>(interval);
                context->icy_audio_remaining = context->icy_meta_interval;
                context->icy_metadata_remaining = 0;
            }
        }
        return ESP_OK;
    }
    // Audio bodies are forwarded by download_task's explicit read loop. ESP-IDF
    // does not use this callback's return code to stop esp_http_client_perform.
    return ESP_OK;
}

esp_err_t forward_audio_chunk(DownloadContext& context, const uint8_t* bytes, size_t count) {
    if (context.abort.load(std::memory_order_acquire) ||
        !request_is_active(context.requested_slot, context.request_generation,
                           context.slot, context.playback_generation)) return ESP_FAIL;
    if (!context.live_stream && context.downloaded + count > MAX_MP3_BYTES) {
        context.failed = true;
        ESP_LOGE(TAG, "La descarga MP3 supera el límite de la prueba");
        return ESP_FAIL;
    }
    size_t offset = 0;
    size_t forwarded_audio = 0;
    while (offset < count) {
        if (context.live_stream && context.icy_metadata_remaining) {
            const size_t skipped = std::min(context.icy_metadata_remaining, count - offset);
            offset += skipped;
            context.icy_metadata_remaining -= skipped;
            if (!context.icy_metadata_remaining) context.icy_audio_remaining = context.icy_meta_interval;
            continue;
        }
        if (context.live_stream && context.icy_meta_interval && !context.icy_audio_remaining) {
            context.icy_metadata_remaining = static_cast<size_t>(bytes[offset++]) * 16U;
            if (!context.icy_metadata_remaining) context.icy_audio_remaining = context.icy_meta_interval;
            continue;
        }
        size_t audio_bytes = count - offset;
        if (context.live_stream && context.icy_meta_interval) {
            audio_bytes = std::min(audio_bytes, context.icy_audio_remaining);
        }
        size_t sent = 0;
        while (sent < audio_bytes && request_is_active(context.requested_slot,
               context.request_generation, context.slot, context.playback_generation) &&
               !context.abort.load(std::memory_order_acquire)) {
            const size_t written = xStreamBufferSend(context.input, bytes + offset + sent,
                audio_bytes - sent, pdMS_TO_TICKS(100));
            sent += written;
        }
        if (sent != audio_bytes) return ESP_FAIL;
        offset += audio_bytes;
        forwarded_audio += audio_bytes;
        if (context.live_stream && context.icy_meta_interval) {
            context.icy_audio_remaining -= audio_bytes;
        }
    }
    if (!context.live_stream) context.downloaded += count;
    if (context.live_stream && context.priming_phase) {
        context.priming_audio_bytes += forwarded_audio;
        if (context.priming_audio_bytes >= RADIO_PRIME_BYTES) {
            context.priming_complete.store(true, std::memory_order_release);
        }
    }
    return ESP_OK;
}

void download_task(void* argument) {
    auto* context = static_cast<DownloadContext*>(argument);
    esp_err_t result = ESP_FAIL;
    bool continue_radio = true;
    int connection_retries = 0;
    constexpr int MAX_CONNECTION_RETRIES = 1;
    ESP_LOGI(TAG, "Downloader HTTPS iniciado para el hueco %d (%s)", context->slot + 1,
             context->live_stream ? "radio" : "MP3");
    while (continue_radio && request_is_active(context->requested_slot,
           context->request_generation, context->slot, context->playback_generation) &&
           !context->abort.load(std::memory_order_acquire)) {
        esp_http_client_config_t config{};
        config.url = context->url.c_str();
        config.event_handler = http_event;
        config.user_data = context;
        // Short read polling lets a slot change cancel even a stalled response.
        config.timeout_ms = 6000;
        config.crt_bundle_attach = esp_crt_bundle_attach;
        config.buffer_size = 4096;
        config.disable_auto_redirect = true;
        esp_http_client_handle_t client = esp_http_client_init(&config);
        if (!client) break;
        if (!context->range.empty()) {
            esp_http_client_set_header(client, "Range", context->range.c_str());
        }
        if (context->live_stream) {
            esp_http_client_set_header(client, "Icy-MetaData", "0");
        }
        bool response_open = false;
        bool response_finished = false;
        for (int redirect = 0; redirect <= 3; ++redirect) {
            context->redirect_url.clear();
            context->redirect_location_seen = false;
            context->icy_meta_interval = 0;
            context->icy_audio_remaining = 0;
            context->icy_metadata_remaining = 0;
            result = esp_http_client_open(client, 0);
            if (result != ESP_OK) break;
            response_open = true;

            int64_t header_result = -ESP_ERR_HTTP_EAGAIN;
            while (request_is_active(context->requested_slot, context->request_generation,
                   context->slot, context->playback_generation) &&
                   !context->abort.load(std::memory_order_acquire)) {
                header_result = esp_http_client_fetch_headers(client);
                if (header_result != -ESP_ERR_HTTP_EAGAIN) break;
            }
            if (header_result < 0) {
                result = ESP_FAIL;
                break;
            }
            const int status = esp_http_client_get_status_code(client);
            context->status = status;
            if (status >= 300 && status < 400) {
                if (redirect == 3 || !context->redirect_location_seen ||
                    esp_http_client_set_redirection(client) != ESP_OK) {
                    result = ESP_FAIL;
                    break;
                }
                char redirected_url[1024]{};
                if (esp_http_client_get_url(client, redirected_url, sizeof(redirected_url)) != ESP_OK ||
                    !safe_public_https_url(redirected_url)) {
                    result = ESP_FAIL;
                    break;
                }
                esp_http_client_close(client);
                response_open = false;
                continue;
            }
            if (status != context->expected_status) {
                context->failed = true;
                result = ESP_FAIL;
                break;
            }

            connection_retries = 0;
            ESP_LOGI(TAG, "Stream HTTP listo para el hueco %d: HTTP %d", context->slot + 1, status);
            uint8_t body[STREAM_CHUNK_BYTES];
            while (request_is_active(context->requested_slot, context->request_generation,
                   context->slot, context->playback_generation) &&
                   !context->abort.load(std::memory_order_acquire)) {
                const int received = esp_http_client_read(client,
                    reinterpret_cast<char*>(body), sizeof(body));
                if (received > 0) {
                    result = forward_audio_chunk(*context, body, static_cast<size_t>(received));
                    if (result != ESP_OK) break;
                    if (context->live_stream && context->priming_phase &&
                        context->priming_complete.load(std::memory_order_acquire)) {
                        result = ESP_OK;
                        response_finished = true;
                        break;
                    }
                    continue;
                }
                if (received == -ESP_ERR_HTTP_EAGAIN) continue;
                if (received == 0) {
                    result = ESP_OK;
                    response_finished = true;
                } else {
                    result = ESP_FAIL;
                    context->failed = true;
                }
                break;
            }
            break;
        }
        if (response_open) esp_http_client_close(client);
        esp_http_client_cleanup(client);
        ESP_LOGI(TAG, "Downloader del hueco %d terminó: HTTP %d, %s, bytes=%u%s",
                 context->slot + 1, context->status.load(), esp_err_to_name(result),
                 static_cast<unsigned>(context->downloaded), response_finished ? "" : " (cancelado/interrumpido)");

        if (result == ESP_ERR_HTTP_CONNECT && connection_retries < MAX_CONNECTION_RETRIES &&
            request_is_active(context->requested_slot, context->request_generation,
                              context->slot, context->playback_generation) &&
            !context->abort.load(std::memory_order_acquire)) {
            ++connection_retries;
            ESP_LOGW(TAG,
                     "Falló la conexión HTTPS del hueco %d; reintentando (%d/%d), heap interno libre=%u B, bloque mayor=%u B",
                     context->slot + 1, connection_retries, MAX_CONNECTION_RETRIES,
                     static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT)),
                     static_cast<unsigned>(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT)));
            vTaskDelay(pdMS_TO_TICKS(350));
            continue;
        }

        if (context->live_stream && context->priming_phase &&
            context->priming_complete.load(std::memory_order_acquire) &&
            !context->abort.load(std::memory_order_acquire)) {
            // Free TLS and HTTP buffers before opening I2S DMA. Reconnect only
            // after the first PCM write, then keep the radio connection live.
            result = ESP_OK;
            ESP_LOGI(TAG, "Radio precargada; esperando primer bloque PCM antes de abrir el stream continuo");
            while (request_is_active(context->requested_slot, context->request_generation,
                   context->slot, context->playback_generation) &&
                   !context->output_ready.load(std::memory_order_acquire) &&
                   !context->abort.load(std::memory_order_acquire)) {
                vTaskDelay(pdMS_TO_TICKS(20));
            }
            if (!request_is_active(context->requested_slot, context->request_generation,
                                   context->slot, context->playback_generation)) break;
            if (context->abort.load(std::memory_order_acquire)) break;
            context->priming_phase = false;
            context->priming_audio_bytes = 0;
            context->downloaded = 0;
            continue;
        }
        continue_radio = false;
    }
    context->error = result;
    context->done.store(true, std::memory_order_release);
    vTaskDelete(nullptr);
}

struct PrefetchContext {
    const std::atomic<int>* requested_slot = nullptr;
    int slot = -1;
    size_t limit = 0;
    bool failed = false;
    std::vector<uint8_t> bytes;
};

esp_err_t prefetch_event(esp_http_client_event_t* event) {
    auto* context = static_cast<PrefetchContext*>(event->user_data);
    if (event->event_id != HTTP_EVENT_ON_DATA || !event->data || event->data_len <= 0) return ESP_OK;
    if (context->requested_slot->load() != -1) return ESP_FAIL;
    const size_t count = static_cast<size_t>(event->data_len);
    if (esp_http_client_get_status_code(event->client) != 206 ||
        count > context->limit - std::min(context->limit, context->bytes.size())) {
        context->failed = true;
        return ESP_FAIL;
    }
    const auto* data = static_cast<const uint8_t*>(event->data);
    context->bytes.insert(context->bytes.end(), data, data + count);
    return ESP_OK;
}

std::string media_url(const std::string& bucket, const std::string& key) {
    return "https://firebasestorage.googleapis.com/v0/b/" + encode_path(bucket) +
        "/o/" + encode_path(key) + "?alt=media";
}

}  // namespace

PlaybackResult play_stream_url(const std::string& url, esp_audio_simple_dec_type_t decoder_type,
                               bool live_stream, int slot,
                               std::atomic<int>& requested_slot,
                               const std::atomic<uint32_t>& request_generation,
                               uint32_t playback_generation,
                               const uint8_t* prefetched, size_t prefetched_size,
                               PlaybackStartedCallback started_callback,
                               void* callback_context) {
    ESP_LOGI(TAG, "Preparando reproductor del hueco %d: %s, prefijo=%u bytes", slot + 1,
             live_stream ? "radio" : "MP3", static_cast<unsigned>(prefetched_size));
    if (!ensure_speaker()) return PlaybackResult::Failed;
    if (!decoders_registered) {
        if (esp_audio_dec_register_default() != ESP_AUDIO_ERR_OK ||
            esp_audio_simple_dec_register_default() != ESP_AUDIO_ERR_OK) {
            ESP_LOGE(TAG, "No se pudieron registrar los decodificadores de audio");
            return PlaybackResult::Failed;
        }
        decoders_registered = true;
    }

    esp_audio_simple_dec_cfg_t decoder_config{};
    esp_aac_dec_cfg_t aac_config = ESP_AAC_DEC_CONFIG_DEFAULT();
    aac_config.aac_plus_enable = true;
    decoder_config.dec_type = decoder_type;
    if (decoder_type == ESP_AUDIO_SIMPLE_DEC_TYPE_AAC) {
        decoder_config.dec_cfg = &aac_config;
        decoder_config.cfg_size = sizeof(aac_config);
    }
    decoder_config.use_frame_dec = false;
    esp_audio_simple_dec_handle_t decoder = nullptr;
    if (esp_audio_simple_dec_open(&decoder_config, &decoder) != ESP_AUDIO_ERR_OK || !decoder) {
        ESP_LOGE(TAG, "No se pudo abrir el decodificador de audio");
        return PlaybackResult::Failed;
    }

    StreamContext context{};
    context.slot = slot;
    context.requested_slot = &requested_slot;
    context.request_generation = &request_generation;
    context.playback_generation = playback_generation;
    context.live_stream = live_stream;
    context.decoder = decoder;
    context.started_callback = started_callback;
    context.callback_context = callback_context;
    context.pcm = static_cast<uint8_t*>(std::malloc(context.pcm_capacity));
    if (!context.pcm) {
        esp_audio_simple_dec_close(decoder);
        return PlaybackResult::Failed;
    }

    // Keep FreeRTOS control metadata in internal RAM; only the byte ring lives in PSRAM.
    context.input_control = static_cast<StaticStreamBuffer_t*>(
        heap_caps_calloc(1, sizeof(StaticStreamBuffer_t), MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT));
    context.input_storage = static_cast<uint8_t*>(
        heap_caps_malloc(STREAM_BUFFER_BYTES, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
    if (context.input_control && context.input_storage) {
        context.input = xStreamBufferCreateStatic(STREAM_BUFFER_BYTES, STREAM_CHUNK_BYTES,
                                                   context.input_storage, context.input_control);
    }
    if (!context.input) {
        destroy_input_buffer(context);
        std::free(context.pcm);
        esp_audio_simple_dec_close(decoder);
        ESP_LOGE(TAG, "No se pudo reservar el buffer de streaming en PSRAM");
        return PlaybackResult::Failed;
    }
    ESP_LOGI(TAG, "Decodificador y buffer listos para el hueco %d", slot + 1);

    if (prefetched && prefetched_size) {
        const size_t seeded = xStreamBufferSend(context.input, prefetched, prefetched_size, 0);
        if (seeded != prefetched_size) {
            destroy_input_buffer(context);
            std::free(context.pcm);
            esp_audio_simple_dec_close(decoder);
            return PlaybackResult::Failed;
        }
    }

    DownloadContext download{};
    download.input = context.input;
    download.requested_slot = &requested_slot;
    download.request_generation = &request_generation;
    download.playback_generation = playback_generation;
    download.slot = slot;
    download.live_stream = live_stream;
    download.priming_phase = live_stream;
    context.radio_output_ready = live_stream ? &download.output_ready : nullptr;
    const bool complete_prefix = !live_stream && prefetched && prefetched_size &&
        prefetched_size < PREFETCH_BYTES;
    download.expected_status = !live_stream && prefetched && prefetched_size && !complete_prefix
        ? 206 : 200;
    download.url = url;
    bool downloader_started = complete_prefix;
    if (complete_prefix) {
        download.done = true;
        download.status = 200;
        download.error = ESP_OK;
    } else {
        if (!live_stream && prefetched && prefetched_size) {
            char range[64];
            std::snprintf(range, sizeof(range), "bytes=%u-", static_cast<unsigned>(prefetched_size));
            download.range = range;
        }
        // Let the prefetched bytes initialize I2S and start PCM output before
        // the HTTPS task takes internal RAM for its TLS handshake and buffers.
        if (live_stream || !prefetched || prefetched_size == 0) {
            downloader_started = xTaskCreate(download_task, "sonoro_http_audio", 12288,
                                             &download, 4, nullptr) == pdPASS;
            if (!downloader_started) {
                download.error = ESP_ERR_NO_MEM;
                download.done = true;
            }
        }
    }
    auto start_downloader = [&]() {
        if (downloader_started || complete_prefix || download.done.load()) return;
        downloader_started = xTaskCreate(download_task, "sonoro_http_audio", 12288,
                                         &download, 4, nullptr) == pdPASS;
        if (!downloader_started) {
            download.error = ESP_ERR_NO_MEM;
            download.done = true;
            ESP_LOGE(TAG, "No se pudo iniciar la descarga de audio");
        } else {
            ESP_LOGI(TAG, "Salida de audio iniciada; comienza el streaming HTTPS restante");
        }
    };
    if (!downloader_started && !complete_prefix &&
        (live_stream || !prefetched || prefetched_size == 0)) {
        ESP_LOGE(TAG, "No se pudo iniciar la descarga de audio");
    }

    ESP_LOGI(TAG, "%s del hueco %d con buffer de %u bytes%s",
             live_stream ? "Radio en directo" : "Reproducción MP3", slot + 1,
             static_cast<unsigned>(STREAM_BUFFER_BYTES),
             prefetched_size ? " y prefijo precargado" : "");
    const TickType_t playback_start = xTaskGetTickCount();
    while (live_stream && request_is_active(&requested_slot, &request_generation,
           slot, playback_generation) && !download.priming_complete.load(std::memory_order_acquire) &&
           !download.done.load(std::memory_order_acquire)) {
        vTaskDelay(pdMS_TO_TICKS(20));
    }
    uint8_t input_bytes[STREAM_CHUNK_BYTES];
    bool decode_failed = false;
    while (request_is_active(&requested_slot, &request_generation, slot, playback_generation) &&
           (downloader_started || xStreamBufferBytesAvailable(context.input) ||
            (!complete_prefix && !downloader_started && !download.done.load()))) {
        if (!context.saw_audio && xTaskGetTickCount() - playback_start >= FIRST_PCM_TIMEOUT) {
            decode_failed = true;
            download.abort.store(true, std::memory_order_release);
            ESP_LOGE(TAG, "El hueco %d no produjo audio PCM en 30 s; se cancela para evitar loader permanente",
                     slot + 1);
            break;
        }
        const size_t received = xStreamBufferReceive(context.input, input_bytes, sizeof(input_bytes),
                                                      pdMS_TO_TICKS(250));
        if (received) {
            if (decode_chunk(context, input_bytes, received) != ESP_OK) {
                decode_failed = true;
                download.abort.store(true, std::memory_order_release);
                break;
            }
            if (live_stream && download.priming_complete.load(std::memory_order_acquire) &&
                !context.saw_audio && xStreamBufferBytesAvailable(context.input) == 0) {
                decode_failed = true;
                download.abort.store(true, std::memory_order_release);
                ESP_LOGE(TAG, "La emisora no produjo PCM con el códec anunciado");
                break;
            }
            if (!downloader_started && context.saw_audio) start_downloader();
            continue;
        }
        if (!downloader_started && !complete_prefix &&
            xStreamBufferBytesAvailable(context.input) == 0) {
            start_downloader();
        }
        if (download.done.load()) break;
    }
    // Wait for HTTP cleanup to finish. The task publishes done only after it no
    // longer touches the stream buffer or DownloadContext, avoiding a teardown race.
    while (!complete_prefix && downloader_started && !download.done.load(std::memory_order_acquire)) {
        vTaskDelay(pdMS_TO_TICKS(10));
    }

    if (context.codec_open) {
        esp_codec_dev_close(speaker);
        bsp_audio_poweramp_enable(false);
    }
    esp_audio_simple_dec_close(decoder);
    std::free(context.pcm);
    destroy_input_buffer(context);

    if (!request_is_active(&requested_slot, &request_generation, slot, playback_generation))
        return PlaybackResult::Cancelled;
    if (download.error.load() != ESP_OK || download.status.load() != download.expected_status ||
        download.failed.load() || decode_failed || context.failed || !context.saw_audio) {
        ESP_LOGE(TAG, "Falló la reproducción del hueco %d (HTTP %d, %s)", slot + 1,
                 download.status.load(), esp_err_to_name(static_cast<esp_err_t>(download.error.load())));
        return PlaybackResult::Failed;
    }
    if (!live_stream) {
        ESP_LOGI(TAG, "Reproducción terminada del hueco %d (%u bytes recibidos)", slot + 1,
                 static_cast<unsigned>(context.downloaded + download.downloaded));
    } else {
        ESP_LOGW(TAG, "El servidor de radio del hueco %d cerró el flujo", slot + 1);
    }
    return PlaybackResult::Completed;
}

PlaybackResult play_storage_mp3(const std::string& bucket, const std::string& audio_key,
                               const std::string& hash, int slot,
                               std::atomic<int>& requested_slot,
                               const std::atomic<uint32_t>& request_generation,
                               uint32_t playback_generation,
                               const uint8_t* prefetched, size_t prefetched_size,
                               PlaybackStartedCallback started_callback,
                               void* callback_context) {
    if (!valid_audio_key(audio_key, hash) || bucket.empty()) {
        ESP_LOGE(TAG, "La selección no contiene una ruta MP3 válida");
        return PlaybackResult::Failed;
    }
    return play_stream_url(media_url(bucket, audio_key), ESP_AUDIO_SIMPLE_DEC_TYPE_MP3, false,
        slot, requested_slot, request_generation, playback_generation, prefetched, prefetched_size,
        started_callback, callback_context);
}

PlaybackResult play_radio_stream(const std::string& url, const std::string& codec, int slot,
                                std::atomic<int>& requested_slot,
                                const std::atomic<uint32_t>& request_generation,
                                uint32_t playback_generation,
                                PlaybackStartedCallback started_callback,
                                void* callback_context) {
    if (!safe_public_https_url(url)) {
        ESP_LOGE(TAG, "URL de radio rechazada: debe ser HTTPS y resolver a IPv4 pública");
        return PlaybackResult::Failed;
    }
    std::string normalized;
    normalized.reserve(codec.size());
    for (const unsigned char ch : codec) {
        if (ch != ' ' && ch != '-' && ch != '+') normalized.push_back(static_cast<char>(std::toupper(ch)));
    }
    esp_audio_simple_dec_type_t decoder_type = ESP_AUDIO_SIMPLE_DEC_TYPE_MP3;
    if (normalized.empty() || normalized == "MP3" || normalized == "MPEG") {
        if (normalized.empty()) ESP_LOGW(TAG, "Radio sin metadato de códec; se prueba MP3");
    } else if (normalized == "AAC" || normalized == "AACPLUS" || normalized == "HEAAC") {
        decoder_type = ESP_AUDIO_SIMPLE_DEC_TYPE_AAC;
    } else {
        ESP_LOGE(TAG, "Códec de radio no compatible con esta prueba: %s", codec.c_str());
        return PlaybackResult::Failed;
    }
    return play_stream_url(url, decoder_type, true, slot, requested_slot, request_generation,
        playback_generation, nullptr, 0, started_callback, callback_context);
}

bool prefetch_storage_mp3(const std::string& bucket, const std::string& audio_key,
                          const std::string& hash, int slot,
                          const std::atomic<int>& requested_slot,
                          uint8_t*& data, size_t& size) {
    data = nullptr;
    size = 0;
    if (!valid_audio_key(audio_key, hash) || bucket.empty() || requested_slot.load() != -1) return false;
    PrefetchContext context{};
    context.slot = slot;
    context.requested_slot = &requested_slot;
    context.limit = PREFETCH_BYTES;
    const std::string url = media_url(bucket, audio_key);
    esp_http_client_config_t config{};
    config.url = url.c_str();
    config.event_handler = prefetch_event;
    config.user_data = &context;
    config.timeout_ms = 20000;
    config.crt_bundle_attach = esp_crt_bundle_attach;
    config.buffer_size = 4096;
    esp_http_client_handle_t client = esp_http_client_init(&config);
    if (!client) return false;
    char range[64];
    std::snprintf(range, sizeof(range), "bytes=0-%u", static_cast<unsigned>(PREFETCH_BYTES - 1));
    esp_http_client_set_header(client, "Range", range);
    const esp_err_t result = esp_http_client_perform(client);
    const int status = esp_http_client_get_status_code(client);
    esp_http_client_cleanup(client);
    if (result != ESP_OK || status != 206 || context.failed || context.bytes.empty() ||
        requested_slot.load() != -1) return false;
    auto* cached = static_cast<uint8_t*>(heap_caps_malloc(
        context.bytes.size(), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
    if (!cached) return false;
    std::memcpy(cached, context.bytes.data(), context.bytes.size());
    data = cached;
    size = context.bytes.size();
    ESP_LOGI(TAG, "Precargados %u bytes iniciales del hueco %d en PSRAM",
             static_cast<unsigned>(size), slot + 1);
    return true;
}

}  // namespace sonoro
