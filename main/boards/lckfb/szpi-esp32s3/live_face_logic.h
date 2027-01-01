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

inline int FaceCenterY(int top_bar_bottom) {
    if (top_bar_bottom < 0)
        top_bar_bottom = 0;
    return (top_bar_bottom + kSubtitleTop) / 2;
}

enum class Action {
    None,
    Clap,
    HandsUp,
    Nod,
    Spin,
    WaveHello,
    WaveBye,
    Laugh,
    Surprise,
    Pout,
    Yawn,
    Kiss,
    Shy,
    Eat,
    Dance,
    Hiccup
};
enum class ToyId {
    None,
    Animal,
    Transport,
    Dots,
    Puzzle,
    Clock,
    Bubbles,
    Paint,
    Music,
    Xylo,
    Ball,
    Blocks
};

inline Action MatchAction(const char* text) {
    if (!text || !text[0])
        return Action::None;
    if (Contains(text, "拍拍手") || Contains(text, "鼓掌"))
        return Action::Clap;
    if (Contains(text, "举高高"))
        return Action::HandsUp;
    if (Contains(text, "点点头"))
        return Action::Nod;
    if (Contains(text, "转圈圈"))
        return Action::Spin;
    if (Contains(text, "你好"))
        return Action::WaveHello;
    if (Contains(text, "拜拜") || Contains(text, "再见"))
        return Action::WaveBye;
    if (Contains(text, "哈哈") || Contains(text, "大笑") || Contains(text, "笑一个"))
        return Action::Laugh;
    if (Contains(text, "吃惊") || Contains(text, "吓一跳"))
        return Action::Surprise;
    if (Contains(text, "嘟嘴") || Contains(text, "不高兴") || Contains(text, "委屈"))
        return Action::Pout;
    if (Contains(text, "打哈欠") || Contains(text, "好困") || Contains(text, "困了"))
        return Action::Yawn;
    if (Contains(text, "亲亲") || Contains(text, "飞吻") || Contains(text, "么么"))
        return Action::Kiss;
    if (Contains(text, "害羞"))
        return Action::Shy;
    if (Contains(text, "吃饭") || Contains(text, "吃东西") || Contains(text, "嚼嚼") ||
        Contains(text, "真好吃"))
        return Action::Eat;
    if (Contains(text, "跳舞"))
        return Action::Dance;
    if (Contains(text, "打喷嚏") || Contains(text, "打嗝"))
        return Action::Hiccup;
    return Action::None;
}

inline Action MatchActionName(const char* name) {
    if (!name || !name[0])
        return Action::None;
    if (Contains(name, "clap") || Contains(name, "拍拍手") || Contains(name, "鼓掌"))
        return Action::Clap;
    if (Contains(name, "hands_up") || Contains(name, "举高高"))
        return Action::HandsUp;
    if (Contains(name, "nod") || Contains(name, "点点头"))
        return Action::Nod;
    if (Contains(name, "spin") || Contains(name, "转圈圈"))
        return Action::Spin;
    if (Contains(name, "wave_hello") || Contains(name, "hello") || Contains(name, "你好"))
        return Action::WaveHello;
    if (Contains(name, "wave_bye") || Contains(name, "bye") || Contains(name, "拜拜") ||
        Contains(name, "再见"))
        return Action::WaveBye;
    if (Contains(name, "laugh") || Contains(name, "大笑") || Contains(name, "哈哈"))
        return Action::Laugh;
    if (Contains(name, "surprise") || Contains(name, "吃惊"))
        return Action::Surprise;
    if (Contains(name, "pout") || Contains(name, "嘟嘴"))
        return Action::Pout;
    if (Contains(name, "yawn") || Contains(name, "哈欠") || Contains(name, "好困"))
        return Action::Yawn;
    if (Contains(name, "kiss") || Contains(name, "亲亲") || Contains(name, "飞吻"))
        return Action::Kiss;
    if (Contains(name, "shy") || Contains(name, "害羞"))
        return Action::Shy;
    if (Contains(name, "eat") || Contains(name, "吃饭") || Contains(name, "嚼嚼"))
        return Action::Eat;
    if (Contains(name, "dance") || Contains(name, "跳舞"))
        return Action::Dance;
    if (Contains(name, "hiccup") || Contains(name, "打嗝") || Contains(name, "打喷嚏"))
        return Action::Hiccup;
    return Action::None;
}

inline uint32_t ActionHoldMs(Action action) {
    if (action == Action::Dance)
        return 3200;
    if (action == Action::Yawn || action == Action::Eat)
        return 2600;
    if (action == Action::WaveHello || action == Action::WaveBye)
        return 2400;
    return 2200;
}

inline ToyId MatchToy(const char* text) {
    if (!text || !text[0])
        return ToyId::None;
    if (Contains(text, "玩泡泡") || Contains(text, "吹泡泡") || Contains(text, "打开泡泡"))
        return ToyId::Bubbles;
    if (Contains(text, "玩滚球") || Contains(text, "打开滚球") || Contains(text, "滚球"))
        return ToyId::Ball;
    if (Contains(text, "弹木琴") || Contains(text, "玩木琴") || Contains(text, "小木琴"))
        return ToyId::Xylo;
    if (Contains(text, "玩涂鸦") || Contains(text, "打开涂鸦") || Contains(text, "画画"))
        return ToyId::Paint;
    if (Contains(text, "听音乐盒") || Contains(text, "音乐盒"))
        return ToyId::Music;
    if (Contains(text, "看动物") || Contains(text, "玩动物") || Contains(text, "小动物"))
        return ToyId::Animal;
    if (Contains(text, "看小车") || Contains(text, "玩小车") || Contains(text, "交通工具"))
        return ToyId::Transport;
    if (Contains(text, "点点点") || Contains(text, "玩点点"))
        return ToyId::Dots;
    if (Contains(text, "玩拼图") || Contains(text, "打开拼图"))
        return ToyId::Puzzle;
    if (Contains(text, "看时钟") || Contains(text, "小时钟"))
        return ToyId::Clock;
    if (Contains(text, "搭积木") || Contains(text, "玩积木") || Contains(text, "积木"))
        return ToyId::Blocks;
    return ToyId::None;
}

inline bool WantsRainbow(const char* text) { return Contains(text, "彩虹"); }

inline uint32_t MatchStarColor(const char* text) {
    if (!text)
        return 0;
    if (Contains(text, "红"))
        return 0xF05A5A;
    if (Contains(text, "橙"))
        return 0xF0A03A;
    if (Contains(text, "黄"))
        return 0xF6C84D;
    if (Contains(text, "绿"))
        return 0x5CBC6A;
    if (Contains(text, "蓝"))
        return 0x4C8FE8;
    if (Contains(text, "紫"))
        return 0xA56BE0;
    if (Contains(text, "粉"))
        return 0xF08AB0;
    return 0;
}

class StarReward {
public:
    static constexpr int kMax = 5;
    static constexpr uint32_t kHoldMs = 4500;

    int count() const { return count_; }
    bool rainbow() const { return rainbow_; }
    uint32_t color() const { return color_; }

    bool Light(uint32_t now, uint32_t color) {
        if (color)
            color_ = color;
        if (count_ < kMax)
            ++count_;
        if (count_ >= kMax) {
            rainbow_ = true;
            clear_at_ = now + kHoldMs;
        }
        return rainbow_;
    }

    void ShowRainbow(uint32_t now) {
        rainbow_ = true;
        if (count_ < kMax)
            count_ = kMax;
        clear_at_ = now + kHoldMs;
    }

    bool Tick(uint32_t now) {
        if (clear_at_ != 0 && now >= clear_at_) {
            Reset();
            return true;
        }
        return false;
    }

    void Reset() {
        count_ = 0;
        rainbow_ = false;
        clear_at_ = 0;
        color_ = 0xF6C84D;
    }

private:
    int count_ = 0;
    bool rainbow_ = false;
    uint32_t clear_at_ = 0;
    uint32_t color_ = 0xF6C84D;
};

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
