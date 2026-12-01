#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <string>

namespace sonoro {

enum class PlaybackResult { Completed, Cancelled, Failed };
using PlaybackStartedCallback = void (*)(void* context);

PlaybackResult play_storage_mp3(const std::string& bucket, const std::string& audio_key,
                               const std::string& frame_hash, int slot,
                               std::atomic<int>& requested_slot,
                               const std::atomic<uint32_t>& request_generation,
                               uint32_t playback_generation,
                               const uint8_t* prefetched, size_t prefetched_size,
                               PlaybackStartedCallback started_callback = nullptr,
                               void* callback_context = nullptr);
PlaybackResult play_radio_stream(const std::string& url, const std::string& codec,
                                int slot, std::atomic<int>& requested_slot,
                                const std::atomic<uint32_t>& request_generation,
                                uint32_t playback_generation,
                                PlaybackStartedCallback started_callback = nullptr,
                                void* callback_context = nullptr);
bool prefetch_storage_mp3(const std::string& bucket, const std::string& audio_key,
                          const std::string& frame_hash, int slot,
                          const std::atomic<int>& requested_slot,
                          uint8_t*& data, size_t& size);

}  // namespace sonoro
