"""Host checks for the five gentle toddler toys and their board wiring."""
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
BOARD = ROOT / "main/boards/lckfb/szpi-esp32s3"


class GentlePlayTests(unittest.TestCase):
    def test_sources_and_board(self):
        games = {
            "bubble_game.cc": "泡泡",
            "paint_game.cc": "涂鸦",
            "music_box_game.cc": "音乐盒",
            "xylophone_game.cc": "小木琴",
            "tilt_ball_game.cc": "滚球",
            "block_stack_game.cc": "积木",
        }
        font = (BOARD / "animal_game_font.c").read_text()
        for name, label in games.items():
            source = (BOARD / name).read_text()
            self.assertIn(f'"{label}"', source)
            self.assertIn("RequestExit", source)
            self.assertIn("BeginLocalInteraction", source)
            self.assertIn("家长长按再玩", source)
            self.assertIn("返回", source)
            for forbidden in ("lv_screen_load", "lv_obj_clean", "nvs_", "esp_restart"):
                self.assertNotIn(forbidden, source)
            for character in label:
                self.assertIn(f"U+{ord(character):04X}", font)
        bubble = (BOARD / "bubble_game.cc").read_text()
        self.assertIn("ResetDecoder()", bubble)
        self.assertIn("Cue::Pop", bubble)
        self.assertIn("Application::GetInstance().Schedule", bubble)
        paint = (BOARD / "paint_game.cc").read_text()
        self.assertIn("kClearHoldMs", paint)
        self.assertIn("长按清空", paint)
        board = (BOARD / "lichuang_dev_board.cc").read_text()
        for pointer in ("bubble_game_", "paint_game_", "music_box_game_", "xylophone_game_",
                        "tilt_ball_game_", "block_game_"):
            self.assertIn(f"{pointer}->RequestExit()", board)
            self.assertEqual(board.count(f"({pointer} && {pointer}->IsVisible())"), 5)
        layout = (BOARD / "home_entry_layout.h").read_text()
        self.assertIn("GetTopBarBottom() + 6", layout)
        self.assertIn("ToyShelfOwnsHome", layout)
        shelf = (BOARD / "toy_shelf.cc").read_text()
        self.assertIn('"玩具"', shelf)
        self.assertIn("LV_SYMBOL_LEFT", shelf)
        board = (BOARD / "lichuang_dev_board.cc").read_text()
        self.assertIn("toy_shelf_->RequestExit()", board)
        self.assertEqual(board.count("(toy_shelf_ && toy_shelf_->IsVisible())"), 5)
        layout = (BOARD / "home_entry_layout.h").read_text()
        self.assertIn("kHomeToyW = 96", layout)
        self.assertIn("kHomeToyH = 44", layout)
        self.assertIn("kHomeToyX = 8", layout)
        font = (BOARD / "animal_game_font.c").read_text()
        for character in "玩具":
            self.assertIn(f"U+{ord(character):04X}", font)


if __name__ == "__main__":
    unittest.main()
