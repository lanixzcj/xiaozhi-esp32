"""Host checks for the lichuang home-screen live face and peekaboo rules."""
import subprocess
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
BOARD = ROOT / "main/boards/lckfb/szpi-esp32s3"


class LiveFaceTests(unittest.TestCase):
    def test_board_wiring_and_audio_schedule(self):
        board = (BOARD / "lichuang_dev_board.cc").read_text()
        face = (BOARD / "live_face.cc").read_text()
        self.assertIn("live_face_->Initialize()", board)
        self.assertIn("self.screen.peekaboo", board)
        self.assertIn("self.screen.play_action", board)
        self.assertIn("self.toy.open", board)
        self.assertIn("SetPreviewCallback", board)
        self.assertIn("SetPreviewCovering", face)
        lcd = (ROOT / "main/display/lcd_display.cc").read_text()
        self.assertIn("preview_callback_", lcd)
        stock = lcd.split("void LcdDisplay::SetStockFaceHidden")[1].split("void LcdDisplay::SetPreviewCallback")[0]
        self.assertNotIn("apply(preview_image_)", stock)
        self.assertNotIn("preview_image_, LV_OBJ_FLAG_HIDDEN", stock)
        self.assertIn("OnSpokenText", board)
        self.assertIn("Application::GetInstance().Schedule", face)
        self.assertIn("PlayLocalInteractionSound", face)
        self.assertIn("ResetDecoder()", face)
        self.assertNotIn("PlayLocalInteractionSound", face.split("void LiveFace::Event")[1])
        self.assertIn("HomeBusy()", face)
        self.assertIn("tilt_.Read", face)
        self.assertIn("lv_screen_active()", face)
        self.assertIn("RaiseToyButton()", face)
        checker = (BOARD / "tools/host_ui/face_check.cc").read_text()
        self.assertIn("lv_indev_search_obj", checker)
        self.assertIn("toy_hit == toy", checker)
        app = (ROOT / "main/application.cc").read_text()
        self.assertIn('OnSpokenText("user"', app)
        self.assertIn('OnSpokenText("assistant"', app)
        self.assertIn("SetHomeCueActive", app)
        self.assertNotIn("boot volume", face.lower())

    def test_logic_keywords_tilt_shake_and_peekaboo(self):
        driver = r'''
#include "live_face_logic.h"
#include "shake_detector.h"
#include <cassert>
int main() {
    using namespace LiveFaceLogic;
    assert(MatchPeekPhrase("藏猫猫") == PeekPhrase::Hide);
    assert(MatchPeekPhrase("捂住眼睛") == PeekPhrase::Hide);
    assert(MatchPeekPhrase("出来") == PeekPhrase::Reveal);
    assert(MatchPeekPhrase("今天天气") == PeekPhrase::None);
    assert(HitZone(20, 40, 24, 30) == Zone::Ignore);
    assert(HitZone(172, 68, 24, 30) == Zone::Head);
    assert(HitZone(172, 120, 24, 30) == Zone::Nose);
    assert(HitZone(210, 124, 24, 30) == Zone::Cheek);
    assert(HitZone(40, 160, 24, 30) == Zone::Look);
    assert(LeanPixels(20) == 0);
    assert(LeanPixels(240) == 3);
    assert(LeanPixels(2000) == 6);
    Peekaboo peek;
    assert(peek.StartHide(10));
    assert(peek.Reveal(20));
    assert(peek.Tick(20 + kPeekRevealMs));
    KeywordGate gate;
    assert(gate.Accept(PeekPhrase::Hide, "藏猫猫", 100));
    assert(!gate.Accept(PeekPhrase::Hide, "藏猫猫", 200));
    assert(gate.Accept(PeekPhrase::Hide, "藏猫猫", 100 + kKeywordCooldownMs));
    ShakeDetector shake;
    assert(!shake.Feed(0, 0, 8192, 0));
    bool fired = false;
    for (int i = 1; i <= 6; ++i) {
        int16_t x = (i % 2) ? 6500 : -6500;
        fired = shake.Feed(x, 0, 8192, i * 50) || fired;
    }
    assert(fired);
    assert(FaceCenterY(24) == 112);
    assert(MatchAction("拍拍手") == Action::Clap);
    assert(MatchAction("举高高") == Action::HandsUp);
    assert(MatchAction("点点头") == Action::Nod);
    assert(MatchAction("转圈圈") == Action::Spin);
    assert(MatchAction("你好呀") == Action::WaveHello);
    assert(MatchAction("拜拜") == Action::WaveBye);
    assert(MatchAction("哈哈") == Action::Laugh);
    assert(MatchAction("吃惊") == Action::Surprise);
    assert(MatchAction("嘟嘴") == Action::Pout);
    assert(MatchAction("打哈欠") == Action::Yawn);
    assert(MatchAction("亲亲") == Action::Kiss);
    assert(MatchAction("害羞") == Action::Shy);
    assert(MatchAction("真好吃") == Action::Eat);
    assert(MatchAction("跳舞") == Action::Dance);
    assert(MatchAction("打嗝") == Action::Hiccup);
    assert(MatchActionName("wave_hello") == Action::WaveHello);
    assert(MatchActionName("dance") == Action::Dance);
    assert(MatchToy("玩泡泡") == ToyId::Bubbles);
    assert(MatchToy("滚球") == ToyId::Ball);
    assert(MatchToy("小木琴") == ToyId::Xylo);
    assert(MatchToy("搭积木") == ToyId::Blocks);
    assert(MatchToy("玩积木") == ToyId::Blocks);
    assert(MatchToy("今天天气") == ToyId::None);
    assert(WantsRainbow("看彩虹"));
    assert(MatchStarColor("蓝色") == 0x4C8FE8);
    StarReward stars;
    assert(!stars.Light(10, 0xF05A5A));
    assert(stars.count() == 1 && stars.color() == 0xF05A5A);
    stars.Light(20, 0);
    stars.Light(30, 0);
    stars.Light(40, 0);
    assert(stars.Light(50, 0));
    assert(stars.rainbow() && stars.count() == 5);
    assert(!stars.Tick(50 + StarReward::kHoldMs - 1));
    assert(stars.Tick(50 + StarReward::kHoldMs));
    assert(stars.count() == 0 && !stars.rainbow());
    stars.ShowRainbow(100);
    assert(stars.rainbow());
}
'''
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            source = root / "check.cc"
            source.write_text(driver)
            binary = root / "check"
            subprocess.run(
                ["g++", "-std=c++17", "-I", str(BOARD), str(source), "-o", str(binary)],
                check=True,
            )
            subprocess.run([str(binary)], check=True)


if __name__ == "__main__":
    unittest.main()
