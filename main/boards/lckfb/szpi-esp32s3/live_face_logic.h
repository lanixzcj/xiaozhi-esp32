#pragma once

#include <cstdint>
#include <cstring>
#include <string>

// Pure home-screen face rules. Host tests exercise these without LVGL or I2C.
namespace LiveFaceLogic {

constexpr int kScreenW = 320;
constexpr int kScreenH = 240;
constexpr int kHeadCx = 172;
constexpr int kHeadCy = 112;
constexpr int kHeadR = 64;
constexpr int kHitR = 82;
constexpr int kToyX = 8;
constexpr int kToyW = 96;
constexpr int kToyH = 44;
constexpr int kSubtitleTop = 200;
constexpr uint32_t kTouchCooldownMs = 500;
constexpr uint32_t kBlinkHoldMs = 140;
constexpr uint32_t kLookHoldMs = 700;
constexpr uint32_t kDizzyMs = 1800;
constexpr uint32_t kPeekHideMs = 9000;
constexpr uint32_t kPeekRevealMs = 1800;
constexpr uint32_t kKeywordCooldownMs = 2500;
constexpr int kTiltDeadzoneMg = 90;
constexpr int kTiltMaxPx = 6;

enum class Zone { Ignore, Look, Head, Nose, Cheek };
enum class PeekPhrase { None, Hide, Reveal };
enum class PeekState { Idle, Hiding, Revealing };

inline bool Contains(const char* text, const char* needle) {
    return text && needle && std::strstr(text, needle) != nullptr;
}

inline PeekPhrase MatchPeekPhrase(const char* text) {
    if (!text || !text[0])
        return PeekPhrase::None;
    if (Contains(text, "藏猫猫") || Contains(text, "躲猫猫") || Contains(text, "藏起来") ||
        Contains(text, "捂住眼睛") || Contains(text, "捂眼睛") || Contains(text, "peekaboo") ||
        Contains(text, "Peekaboo") || Contains(text, "PeekABoo"))
        return PeekPhrase::Hide;
    if (Contains(text, "在哪里") || Contains(text, "在哪") || Contains(text, "出来") ||
        Contains(text, "找到") || Contains(text, "哇"))
        return PeekPhrase::Reveal;
    return PeekPhrase::None;
}

inline bool IgnoredTouch(int x, int y, int top_bar_bottom, int toy_y) {
    if (y < top_bar_bottom)
        return true;
    if (x >= kToyX && x < kToyX + kToyW && y >= toy_y && y < toy_y + kToyH)
        return true;
    if (y >= kSubtitleTop)
        return true;
    return false;
}

inline Zone HitZone(int x, int y, int top_bar_bottom, int toy_y) {
    if (IgnoredTouch(x, y, top_bar_bottom, toy_y))
        return Zone::Ignore;
    const int dx = x - kHeadCx;
    const int dy = y - kHeadCy;
    if (dx * dx + dy * dy > kHitR * kHitR)
        return Zone::Look;
    if (y < kHeadCy - 16)
        return Zone::Head;
    if (dx > -24 && dx < 24 && y >= kHeadCy - 8 && y <= kHeadCy + 28)
        return Zone::Nose;
    if (dx <= -24 || dx >= 24)
        return Zone::Cheek;
    return Zone::Look;
}

inline int LeanPixels(int pull_mg) {
    if (pull_mg > -kTiltDeadzoneMg && pull_mg < kTiltDeadzoneMg)
        return 0;
    int px = pull_mg / 80;
    if (px > kTiltMaxPx)
        px = kTiltMaxPx;
    if (px < -kTiltMaxPx)
        px = -kTiltMaxPx;
    return px;
}

class Peekaboo {
public:
    PeekState state() const { return state_; }
    uint32_t entered_ms() const { return entered_ms_; }

    bool StartHide(uint32_t now) {
        if (state_ != PeekState::Idle)
            return false;
        state_ = PeekState::Hiding;
        entered_ms_ = now;
        return true;
    }

    bool Reveal(uint32_t now) {
        if (state_ != PeekState::Hiding)
            return false;
        state_ = PeekState::Revealing;
        entered_ms_ = now;
        return true;
    }

    // Returns true when the live face should come back.
    bool Tick(uint32_t now) {
        if (state_ == PeekState::Hiding && uint32_t(now - entered_ms_) >= kPeekHideMs) {
            Reveal(now);
            return false;
        }
        if (state_ == PeekState::Revealing && uint32_t(now - entered_ms_) >= kPeekRevealMs) {
            state_ = PeekState::Idle;
            entered_ms_ = now;
            return true;
        }
        return false;
    }

    void Reset() {
        state_ = PeekState::Idle;
        entered_ms_ = 0;
    }

private:
    PeekState state_ = PeekState::Idle;
    uint32_t entered_ms_ = 0;
};

class KeywordGate {
public:
    bool Accept(PeekPhrase phrase, const char* text, uint32_t now) {
        if (phrase == PeekPhrase::None || !text)
            return false;
        if (last_phrase_ == phrase && last_text_ == text &&
            uint32_t(now - last_ms_) < kKeywordCooldownMs)
            return false;
        last_phrase_ = phrase;
        last_text_ = text;
        last_ms_ = now;
        return true;
    }

private:
    PeekPhrase last_phrase_ = PeekPhrase::None;
    std::string last_text_;
    uint32_t last_ms_ = 0;
};

}  // namespace LiveFaceLogic
