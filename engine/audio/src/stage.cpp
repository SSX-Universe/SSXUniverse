#include "ssx/audio/stage.h"

#include <algorithm>
#include <cmath>

namespace ssx::audio {
namespace {

constexpr float kTicks = 100.0f;  // a second: how often volumes and pitches move
constexpr float kPi = 3.14159265f;

// How much goes to either side: as much power wherever it comes from. Behind sounds like in front.
void ToSides(float azimuth, float gain, float (&out)[2]) {
  azimuth = std::remainder(azimuth, 2.0f * kPi);
  if (azimuth > kPi * 0.5f) azimuth = kPi - azimuth;
  else if (azimuth < -kPi * 0.5f) azimuth = -kPi - azimuth;
  const float part = (azimuth + kPi * 0.5f) * 0.5f;
  out[0] = std::cos(part) * gain;
  out[1] = std::sin(part) * gain;
}

bool Sound(const Wave& w) { return w.rate > 0 && !w.channels.empty() && w.channels.size() <= 2 && !w.channels[0].empty() && w.channels.back().size() == w.channels[0].size(); }

}  // namespace

float Stage::Chance() {
  chance_ ^= chance_ << 13;
  chance_ ^= chance_ >> 17;
  chance_ ^= chance_ << 5;
  return static_cast<float>(chance_ >> 8) / 8388608.0f - 1.0f;
}

// What a game works out from places can go wrong: a sound that is nowhere is silent, and must not silence all the others in
// the mix.
Stage::Playing Stage::Heard(Playing how) {
  if (std::isfinite(how.volume) && std::isfinite(how.pitch) && std::isfinite(how.azimuth)) return how;
  how.volume = 0.0f, how.pitch = 1.0f, how.azimuth = 0.0f;
  return how;
}

Stage::Id Stage::Play(std::shared_ptr<const Patch> patch, const Playing& how) {
  if (!patch) return 0;
  std::lock_guard<std::mutex> guard(lock_);
  const Id id = ++last_;
  const float cents = Chance() * patch->randomCents;
  bool any = false;
  for (const Layer& layer : patch->layers) {
    if (!layer.wave || !Sound(*layer.wave)) continue;
    Voice v;
    v.id = id;
    v.patch = patch;
    v.layer = &layer;
    v.how = Heard(how);
    v.volume = std::clamp(layer.volume + Chance() * layer.randomVolume, 0.0f, 1.0f);
    v.cents = cents + Chance() * layer.randomCents;
    v.envelope = layer.envelope.empty() ? 1.0f : layer.startVolume;
    v.pointLeft = layer.envelope.empty() ? -1.0f : layer.envelope[0].seconds;
    const auto anywhere = [&](const std::vector<float>& in) { return in.empty() ? size_t{0} : static_cast<size_t>((Chance() + 1.0f) * 0.5f * static_cast<float>(in.size())) % in.size(); };
    v.tremolo = anywhere(layer.tremolo);
    v.vibrato = anywhere(layer.vibrato);
    voices_.push_back(std::move(v));
    any = true;
  }
  return any ? id : 0;
}

// A game may ask after each of its sounds in every step, and in a big race there are hundreds.
std::span<Stage::Voice> Stage::Of(Id id) {
  const auto found = std::ranges::equal_range(voices_, id, {}, &Voice::id);
  return {found.begin(), found.end()};
}

void Stage::Change(Id id, float volume, float pitch, float azimuth) {
  const Playing how = Heard({.volume = volume, .pitch = pitch, .azimuth = azimuth});
  std::lock_guard<std::mutex> guard(lock_);
  for (Voice& v : Of(id)) v.how.volume = how.volume, v.how.pitch = how.pitch, v.how.azimuth = how.azimuth;
}

void Stage::Stop(Id id, float fadeSeconds) {
  std::lock_guard<std::mutex> guard(lock_);
  for (Voice& v : Of(id)) v.fadeBy = std::max(v.fadeBy, 1.0f / std::max(fadeSeconds * kTicks, 1.0f));
}

void Stage::StopAll(float fadeSeconds) {
  std::lock_guard<std::mutex> guard(lock_);
  for (Voice& v : voices_) v.fadeBy = std::max(v.fadeBy, 1.0f / std::max(fadeSeconds * kTicks, 1.0f));
}

bool Stage::Plays(Id id) const {
  std::lock_guard<std::mutex> guard(lock_);
  return std::ranges::binary_search(voices_, id, {}, &Voice::id);
}

void Stage::SetMusic(std::shared_ptr<Stream> music, float volume) {
  std::lock_guard<std::mutex> guard(lock_);
  std::swap(music_, music);  // the old one ends after the lock
  musicGain_ = musicTo_ = volume;
  musicAt_ = 0.0;
  musicFrames_.assign(2, 0.0f);
}

void Stage::SetMusicVolume(float volume) {
  std::lock_guard<std::mutex> guard(lock_);
  musicTo_ = volume;
}

void Stage::SetVolumes(float music, float effects, float voice) {
  std::lock_guard<std::mutex> guard(lock_);
  musicVolume_ = std::clamp(music, 0.0f, 1.0f);
  effectsVolume_ = std::clamp(effects, 0.0f, 1.0f);
  voiceVolume_ = std::clamp(voice, 0.0f, 1.0f);
}

void Stage::Mix(Voice& v, std::vector<float>& mix, int frames) {
  const Layer& layer = *v.layer;
  const Wave& wave = *layer.wave;
  if (v.how.after > 0.0f) {
    v.how.after -= 1.0f / kTicks;
    return;
  }
  // Where everything is after this hundredth of a second.
  if (!layer.envelope.empty()) {
    const Layer::Point& to = layer.envelope[v.point];
    if (v.pointLeft > 0.0f) {
      v.envelope += (to.volume - v.envelope) * std::min(1.0f / (v.pointLeft * kTicks), 1.0f);
      v.pointLeft -= 1.0f / kTicks;
    }
    if (v.pointLeft <= 0.0f && to.seconds >= 0.0f) {
      if (++v.point >= layer.envelope.size()) v.ended = true, v.point = 0;
      else v.pointLeft = layer.envelope[v.point].seconds;
    }
  }
  float gain = v.volume * v.envelope * v.how.volume * (v.how.group == Group::Voice ? voiceVolume_ : effectsVolume_);
  if (!layer.tremolo.empty()) {
    gain *= layer.tremolo[v.tremolo];
    v.tremolo = (v.tremolo + 1) % layer.tremolo.size();
  }
  if (v.fadeBy > 0.0f) {
    v.fade = std::max(v.fade - v.fadeBy, 0.0f);
    v.ended = v.ended || v.fade == 0.0f;
  }
  gain = v.ended ? 0.0f : gain * v.fade;
  float cents = v.cents;
  if (!layer.vibrato.empty()) {
    cents += layer.vibrato[v.vibrato];
    v.vibrato = (v.vibrato + 1) % layer.vibrato.size();
  }
  const double step = std::clamp(static_cast<double>(wave.rate) / rate_ * v.how.pitch * std::exp2(cents / 1200.0f), 0.0, 64.0);

  const size_t channels = wave.channels.size(), length = wave.channels[0].size();
  const bool loops = wave.loops && wave.loopTo <= length && wave.loopFrom < wave.loopTo;
  const size_t end = loops ? wave.loopTo : length;
  float to[2][2] = {}, by[2][2] = {};
  for (size_t c = 0; c < channels; ++c) {
    ToSides(layer.azimuth + v.how.azimuth + (channels == 2 ? (c == 0 ? -kPi : kPi) * 0.5f : 0.0f), gain, to[c]);
    for (int side = 0; side < 2; ++side) {
      if (!v.started) v.gains[c][side] = to[c][side];
      by[c][side] = (to[c][side] - v.gains[c][side]) / static_cast<float>(frames);
    }
  }
  v.started = true;
  for (int f = 0; f < frames; ++f) {
    size_t i = static_cast<size_t>(v.at);
    if (i >= end) {
      if (!loops) {
        v.ended = true;
        break;
      }
      v.at = static_cast<double>(wave.loopFrom) + std::fmod(v.at - static_cast<double>(end), static_cast<double>(end - wave.loopFrom));
      i = static_cast<size_t>(v.at);
    }
    const size_t next = i + 1 < end ? i + 1 : loops ? wave.loopFrom : i;
    const float part = static_cast<float>(v.at - static_cast<double>(i));
    for (size_t c = 0; c < channels; ++c) {
      const float a = wave.channels[c][i], b = wave.channels[c][next], s = a + (b - a) * part;
      for (size_t side = 0; side < 2; ++side) {
        v.gains[c][side] += by[c][side];
        mix[static_cast<size_t>(f) * 2 + side] += s * v.gains[c][side];
      }
    }
    v.at += step;
  }
}

void Stage::Tick(std::vector<float>& mix, int frames, bool waits) {
  mix.assign(static_cast<size_t>(frames) * 2, 0.0f);
  if (music_ && music_->Rate() > 0) {
    const double step = static_cast<double>(music_->Rate()) / rate_, last = musicAt_ + step * frames;
    const size_t have = musicFrames_.size() / 2, need = static_cast<size_t>(last) + 2;
    if (need > have) {
      musicFrames_.resize(need * 2);
      music_->Read(musicFrames_.data() + have * 2, static_cast<int>(need - have), waits);
    }
    const float by = (musicTo_ - musicGain_) / static_cast<float>(frames);
    for (int f = 0; f < frames; ++f) {
      const float gain = (musicGain_ + by * static_cast<float>(f)) * musicVolume_;
      const double at = musicAt_ + step * f;
      const size_t i = static_cast<size_t>(at);
      const float part = static_cast<float>(at - static_cast<double>(i));
      for (size_t side = 0; side < 2; ++side) {
        const float a = musicFrames_[i * 2 + side], b = musicFrames_[i * 2 + 2 + side];
        mix[static_cast<size_t>(f) * 2 + side] += (a + (b - a) * part) * gain;
      }
    }
    musicGain_ = musicTo_;
    const size_t gone = static_cast<size_t>(last);
    musicFrames_.erase(musicFrames_.begin(), musicFrames_.begin() + static_cast<std::ptrdiff_t>(gone * 2));
    musicAt_ = last - static_cast<double>(gone);
  }
  for (Voice& v : voices_) Mix(v, mix, frames);
  std::erase_if(voices_, [](const Voice& v) { return v.ended; });
}

void Stage::Render(i16* out, int frames, bool waits) {
  waits_ = waits;
  std::lock_guard<std::mutex> guard(lock_);
  const size_t wanted = static_cast<size_t>(std::max(frames, 0)) * 2;
  for (size_t done = 0; done < wanted;) {
    if (mixAt_ >= mix_.size()) {
      Tick(mix_, std::max(rate_ / static_cast<int>(kTicks), 1), waits);
      mixAt_ = 0;
      for (size_t i = 0; mirrored_ && i + 1 < mix_.size(); i += 2) std::swap(mix_[i], mix_[i + 1]);
    }
    const size_t now = std::min(wanted - done, mix_.size() - mixAt_);
    for (size_t i = 0; i < now; ++i) out[done + i] = static_cast<i16>(std::lround(std::clamp(mix_[mixAt_ + i], -32768.0f, 32767.0f)));
    done += now;
    mixAt_ += now;
  }
}

}  // namespace ssx::audio
