#include "animal_touch_game.h"
#include "application.h"
#include "block_stack_game.h"
#include "bubble_game.h"
#include "button.h"
#include "clock_tool.h"
#include "codecs/box_audio_codec.h"
#include "config.h"
#include "controlled_trial.h"
#include "display/emote_display.h"
#include "display/lcd_display.h"
#include "dot_tap_game.h"
#include "esp32_camera.h"
#include "i2c_device.h"
#include "live_face.h"
#include "live_face_logic.h"
#include "mcp_server.h"
#include "music_box_game.h"
#include "paint_game.h"
#include "photo_puzzle_game.h"
#include "press_to_talk_mcp_tool.h"
#include "qmi8658.h"
#include "tilt_ball_game.h"
#include "toy_shelf.h"
#include "transport_touch_game.h"
#include "wifi_board.h"
#include "xylophone_game.h"

#include <cstring>

#include <driver/i2c_master.h>
#include <driver/spi_common.h>
#include <esp_lcd_panel_vendor.h>
#include <esp_lcd_touch_ft5x06.h>
#include <esp_log.h>
#include <esp_lvgl_port.h>
#include <lvgl.h>

#define TAG "LichuangDevBoard"

class Pca9557 : public I2cDevice {
public:
    Pca9557(i2c_master_bus_handle_t i2c_bus, uint8_t addr) : I2cDevice(i2c_bus, addr) {
        WriteReg(0x01, 0x03);
        WriteReg(0x03, 0xf8);
    }

    void SetOutputState(uint8_t bit, uint8_t level) {
        uint8_t data = ReadReg(0x01);
        data = (data & ~(1 << bit)) | (level << bit);
        WriteReg(0x01, data);
    }
};

class CustomAudioCodec : public BoxAudioCodec {
private:
    Pca9557* pca9557_;

public:
    CustomAudioCodec(i2c_master_bus_handle_t i2c_bus, Pca9557* pca9557)
        : BoxAudioCodec(i2c_bus, AUDIO_INPUT_SAMPLE_RATE, AUDIO_OUTPUT_SAMPLE_RATE,
                        AUDIO_I2S_GPIO_MCLK, AUDIO_I2S_GPIO_BCLK, AUDIO_I2S_GPIO_WS,
                        AUDIO_I2S_GPIO_DOUT, AUDIO_I2S_GPIO_DIN, GPIO_NUM_NC,
                        AUDIO_CODEC_ES8311_ADDR, AUDIO_CODEC_ES7210_ADDR, AUDIO_INPUT_REFERENCE,
                        28.0f,  // Physical MIC1 gain
                        2,      // Physical MIC3 is the playback reference input
                        0.0f),
          pca9557_(pca9557) {}

    virtual void EnableOutput(bool enable) override {
        BoxAudioCodec::EnableOutput(enable);
        if (enable) {
            pca9557_->SetOutputState(1, 1);
        } else {
            pca9557_->SetOutputState(1, 0);
        }
    }
};

class LichuangDevBoard : public WifiBoard {
private:
    i2c_master_bus_handle_t i2c_bus_;
    i2c_master_dev_handle_t pca9557_handle_;
    Button boot_button_;
    Display* display_;
    Pca9557* pca9557_;
    Esp32Camera* camera_ = nullptr;
    PressToTalkMcpTool* press_to_talk_tool_ = nullptr;
    Qmi8658 imu_;
#ifndef CONFIG_USE_EMOTE_MESSAGE_STYLE
    AnimalTouchGame* animal_game_ = nullptr;
    TransportTouchGame* transport_game_ = nullptr;
    DotTapGame* dot_game_ = nullptr;
    PhotoPuzzleGame* puzzle_game_ = nullptr;
    ClockTool* clock_tool_ = nullptr;
    BubbleGame* bubble_game_ = nullptr;
    PaintGame* paint_game_ = nullptr;
    MusicBoxGame* music_box_game_ = nullptr;
    XylophoneGame* xylophone_game_ = nullptr;
    TiltBallGame* tilt_ball_game_ = nullptr;
    BlockStackGame* block_game_ = nullptr;
    ToyShelf* toy_shelf_ = nullptr;
    LiveFace* live_face_ = nullptr;
#endif

    void InitializeI2c() {
        // Initialize I2C peripheral
        i2c_master_bus_config_t i2c_bus_cfg = {
            .i2c_port = (i2c_port_t)1,
            .sda_io_num = AUDIO_CODEC_I2C_SDA_PIN,
            .scl_io_num = AUDIO_CODEC_I2C_SCL_PIN,
            .clk_source = I2C_CLK_SRC_DEFAULT,
            .glitch_ignore_cnt = 7,
            .intr_priority = 0,
            .trans_queue_depth = 0,
            .flags =
                {
                    .enable_internal_pullup = 1,
                },
        };
        ESP_ERROR_CHECK(i2c_new_master_bus(&i2c_bus_cfg, &i2c_bus_));

        // Initialize PCA9557
        pca9557_ = new Pca9557(i2c_bus_, 0x19);

        // QMI8658 shares this bus. A missing chip must not abort board setup.
        imu_.Init(i2c_bus_);
    }

    void InitializeSpi() {
        spi_bus_config_t buscfg = {};
        buscfg.mosi_io_num = GPIO_NUM_40;
        buscfg.miso_io_num = GPIO_NUM_NC;
        buscfg.sclk_io_num = GPIO_NUM_41;
        buscfg.quadwp_io_num = GPIO_NUM_NC;
        buscfg.quadhd_io_num = GPIO_NUM_NC;
        buscfg.max_transfer_sz = DISPLAY_WIDTH * DISPLAY_HEIGHT * sizeof(uint16_t);
        ESP_ERROR_CHECK(spi_bus_initialize(SPI3_HOST, &buscfg, SPI_DMA_CH_AUTO));
    }

    void InitializeButtons() {
        boot_button_.OnClick([this]() {
            auto& app = Application::GetInstance();
#ifndef CONFIG_USE_EMOTE_MESSAGE_STYLE
            if (clock_tool_ && clock_tool_->IsVisible()) {
                clock_tool_->RequestExit();
                return;
            }
            if (puzzle_game_ && puzzle_game_->IsVisible()) {
                puzzle_game_->RequestExit();
                return;
            }
            if (dot_game_ && dot_game_->IsVisible()) {
                dot_game_->RequestExit();
                return;
            }
            if (transport_game_ && transport_game_->IsVisible()) {
                transport_game_->RequestExit();
                return;
            }
            if (animal_game_ && animal_game_->IsVisible()) {
                animal_game_->RequestExit();
                return;
            }
            if (bubble_game_ && bubble_game_->IsVisible()) {
                bubble_game_->RequestExit();
                return;
            }
            if (paint_game_ && paint_game_->IsVisible()) {
                paint_game_->RequestExit();
                return;
            }
            if (music_box_game_ && music_box_game_->IsVisible()) {
                music_box_game_->RequestExit();
                return;
            }
            if (xylophone_game_ && xylophone_game_->IsVisible()) {
                xylophone_game_->RequestExit();
                return;
            }
            if (tilt_ball_game_ && tilt_ball_game_->IsVisible()) {
                tilt_ball_game_->RequestExit();
                return;
            }
            if (block_game_ && block_game_->IsVisible()) {
                block_game_->RequestExit();
                return;
            }
            if (toy_shelf_ && toy_shelf_->IsVisible()) {
                toy_shelf_->RequestExit();
                return;
            }
#endif
            // During startup (before connected), pressing BOOT button enters Wi-Fi config mode
            // without reboot
            if (app.GetDeviceState() == kDeviceStateStarting) {
                EnterWifiConfigMode();
                return;
            }
            // In press-to-talk mode the click event is handled by press down/up
            if (!press_to_talk_tool_ || !press_to_talk_tool_->IsPressToTalkEnabled()) {
                app.ToggleChatState();
            }
        });

        boot_button_.OnPressDown([this]() {
#ifndef CONFIG_USE_EMOTE_MESSAGE_STYLE
            if ((animal_game_ && animal_game_->IsVisible()) ||
                (transport_game_ && transport_game_->IsVisible()) ||
                (dot_game_ && dot_game_->IsVisible()) ||
                (puzzle_game_ && puzzle_game_->IsVisible()) ||
                (clock_tool_ && clock_tool_->IsVisible()) ||
                (bubble_game_ && bubble_game_->IsVisible()) ||
                (paint_game_ && paint_game_->IsVisible()) ||
                (music_box_game_ && music_box_game_->IsVisible()) ||
                (xylophone_game_ && xylophone_game_->IsVisible()) ||
                (tilt_ball_game_ && tilt_ball_game_->IsVisible()) ||
                (block_game_ && block_game_->IsVisible()) ||
                (toy_shelf_ && toy_shelf_->IsVisible())) {
                return;
            }
#endif
            if (press_to_talk_tool_ && press_to_talk_tool_->IsPressToTalkEnabled()) {
                Application::GetInstance().StartListening();
            }
        });
        boot_button_.OnPressUp([this]() {
#ifndef CONFIG_USE_EMOTE_MESSAGE_STYLE
            if ((animal_game_ && animal_game_->IsVisible()) ||
                (transport_game_ && transport_game_->IsVisible()) ||
                (dot_game_ && dot_game_->IsVisible()) ||
                (puzzle_game_ && puzzle_game_->IsVisible()) ||
                (clock_tool_ && clock_tool_->IsVisible()) ||
                (bubble_game_ && bubble_game_->IsVisible()) ||
                (paint_game_ && paint_game_->IsVisible()) ||
                (music_box_game_ && music_box_game_->IsVisible()) ||
                (xylophone_game_ && xylophone_game_->IsVisible()) ||
                (tilt_ball_game_ && tilt_ball_game_->IsVisible()) ||
                (block_game_ && block_game_->IsVisible()) ||
                (toy_shelf_ && toy_shelf_->IsVisible())) {
                return;
            }
#endif
            if (press_to_talk_tool_ && press_to_talk_tool_->IsPressToTalkEnabled()) {
                Application::GetInstance().StopListening();
            }
        });

#if CONFIG_USE_DEVICE_AEC
        boot_button_.OnDoubleClick([this]() {
#ifndef CONFIG_USE_EMOTE_MESSAGE_STYLE
            if ((animal_game_ && animal_game_->IsVisible()) ||
                (transport_game_ && transport_game_->IsVisible()) ||
                (dot_game_ && dot_game_->IsVisible()) ||
                (puzzle_game_ && puzzle_game_->IsVisible()) ||
                (clock_tool_ && clock_tool_->IsVisible()) ||
                (bubble_game_ && bubble_game_->IsVisible()) ||
                (paint_game_ && paint_game_->IsVisible()) ||
                (music_box_game_ && music_box_game_->IsVisible()) ||
                (xylophone_game_ && xylophone_game_->IsVisible()) ||
                (tilt_ball_game_ && tilt_ball_game_->IsVisible()) ||
                (block_game_ && block_game_->IsVisible()) ||
                (toy_shelf_ && toy_shelf_->IsVisible())) {
                return;
            }
#endif
            auto& app = Application::GetInstance();
            if (app.GetDeviceState() == kDeviceStateIdle) {
                app.SetAecMode(app.GetAecMode() == kAecOff ? kAecOnDeviceSide : kAecOff);
            }
        });
#endif
    }

    void InitializeSt7789Display() {
        esp_lcd_panel_io_handle_t panel_io = nullptr;
        esp_lcd_panel_handle_t panel = nullptr;
        // 液晶屏控制IO初始化
        ESP_LOGD(TAG, "Install panel IO");
        esp_lcd_panel_io_spi_config_t io_config = {};
        io_config.cs_gpio_num = GPIO_NUM_NC;
        io_config.dc_gpio_num = GPIO_NUM_39;
        io_config.spi_mode = 2;
        io_config.pclk_hz = 80 * 1000 * 1000;
        io_config.trans_queue_depth = 10;
        io_config.lcd_cmd_bits = 8;
        io_config.lcd_param_bits = 8;
        ESP_ERROR_CHECK(esp_lcd_new_panel_io_spi(SPI3_HOST, &io_config, &panel_io));

        // 初始化液晶屏驱动芯片ST7789
        ESP_LOGD(TAG, "Install LCD driver");
        esp_lcd_panel_dev_config_t panel_config = {};
        panel_config.reset_gpio_num = GPIO_NUM_NC;
        panel_config.rgb_ele_order = LCD_RGB_ELEMENT_ORDER_RGB;
        panel_config.bits_per_pixel = 16;
        ESP_ERROR_CHECK(esp_lcd_new_panel_st7789(panel_io, &panel_config, &panel));

        esp_lcd_panel_reset(panel);
        pca9557_->SetOutputState(0, 0);

        esp_lcd_panel_init(panel);
        esp_lcd_panel_invert_color(panel, true);
        esp_lcd_panel_swap_xy(panel, DISPLAY_SWAP_XY);
        esp_lcd_panel_mirror(panel, DISPLAY_MIRROR_X, DISPLAY_MIRROR_Y);
        esp_lcd_panel_disp_on_off(panel, true);

#if CONFIG_USE_EMOTE_MESSAGE_STYLE
        display_ = new emote::EmoteDisplay(panel, panel_io, DISPLAY_WIDTH, DISPLAY_HEIGHT);
#else
        display_ = new SpiLcdDisplay(panel_io, panel, DISPLAY_WIDTH, DISPLAY_HEIGHT,
                                     DISPLAY_OFFSET_X, DISPLAY_OFFSET_Y, DISPLAY_MIRROR_X,
                                     DISPLAY_MIRROR_Y, DISPLAY_SWAP_XY);
#endif
    }

    void InitializeTouch() {
        esp_lcd_touch_handle_t tp = nullptr;
        esp_lcd_touch_config_t tp_cfg = {
            .x_max = DISPLAY_HEIGHT,
            .y_max = DISPLAY_WIDTH,
            .rst_gpio_num = GPIO_NUM_NC,  // Shared with LCD reset
            .int_gpio_num = GPIO_NUM_NC,
            .levels =
                {
                    .reset = 0,
                    .interrupt = 0,
                },
            .flags =
                {
                    .swap_xy = 1,
                    .mirror_x = 1,
                    .mirror_y = 0,
                },
        };
        esp_lcd_panel_io_handle_t tp_io_handle = NULL;
        esp_lcd_panel_io_i2c_config_t tp_io_config = {
            .dev_addr = ESP_LCD_TOUCH_IO_I2C_FT5x06_ADDRESS,
            .control_phase_bytes = 1,
            .dc_bit_offset = 0,
            .lcd_cmd_bits = 8,
            .flags = {
                .disable_control_phase = 1,
            }};
        tp_io_config.scl_speed_hz = 400000;

        if (esp_lcd_new_panel_io_i2c(i2c_bus_, &tp_io_config, &tp_io_handle) != ESP_OK) {
            ESP_LOGW(TAG, "Failed to create touch panel IO, continuing without touch");
            return;
        }
        if (esp_lcd_touch_new_i2c_ft5x06(tp_io_handle, &tp_cfg, &tp) != ESP_OK || tp == nullptr) {
            ESP_LOGW(TAG, "FT5x06 touch controller not found, continuing without touch");
            esp_lcd_panel_io_del(tp_io_handle);
            return;
        }

        /* Add touch input (for selected screen) */
        const lvgl_port_touch_cfg_t touch_cfg = {
            .disp = lv_display_get_default(),
            .handle = tp,
        };

        if (touch_cfg.disp) {
            auto touch_input = lvgl_port_add_touch(&touch_cfg);
#ifndef CONFIG_USE_EMOTE_MESSAGE_STYLE
            if (touch_input) {
                animal_game_ = new AnimalTouchGame(display_);
                transport_game_ = new TransportTouchGame(display_);
                dot_game_ = new DotTapGame(display_, &imu_);
                puzzle_game_ = new PhotoPuzzleGame(display_);
                clock_tool_ = new ClockTool(display_);
                bubble_game_ = new BubbleGame(display_, &imu_);
                paint_game_ = new PaintGame(display_);
                music_box_game_ = new MusicBoxGame(display_);
                xylophone_game_ = new XylophoneGame(display_);
                tilt_ball_game_ = new TiltBallGame(display_, &imu_);
                block_game_ = new BlockStackGame(display_);
                toy_shelf_ =
                    new ToyShelf(display_, animal_game_, transport_game_, dot_game_, puzzle_game_,
                                 clock_tool_, bubble_game_, paint_game_, music_box_game_,
                                 xylophone_game_, tilt_ball_game_, block_game_);
                live_face_ = new LiveFace(display_, &imu_, [this]() {
                    return (toy_shelf_ && toy_shelf_->IsVisible()) ||
                           (animal_game_ && animal_game_->IsVisible()) ||
                           (transport_game_ && transport_game_->IsVisible()) ||
                           (dot_game_ && dot_game_->IsVisible()) ||
                           (puzzle_game_ && puzzle_game_->IsVisible()) ||
                           (clock_tool_ && clock_tool_->IsVisible()) ||
                           (bubble_game_ && bubble_game_->IsVisible()) ||
                           (paint_game_ && paint_game_->IsVisible()) ||
                           (music_box_game_ && music_box_game_->IsVisible()) ||
                           (xylophone_game_ && xylophone_game_->IsVisible()) ||
                           (tilt_ball_game_ && tilt_ball_game_->IsVisible()) ||
                           (block_game_ && block_game_->IsVisible());
                });
                // Run after Application has initialized display, audio and callbacks.
                Application::GetInstance().Schedule([this]() {
                    animal_game_->Initialize();
                    transport_game_->Initialize();
                    dot_game_->Initialize();
                    puzzle_game_->Initialize();
                    clock_tool_->Initialize();
                    bubble_game_->Initialize();
                    paint_game_->Initialize();
                    music_box_game_->Initialize();
                    xylophone_game_->Initialize();
                    tilt_ball_game_->Initialize();
                    block_game_->Initialize();
                    toy_shelf_->Initialize();
                    live_face_->Initialize();
                });
            }
#else
            (void)touch_input;
#endif
        } else {
            ESP_LOGE(TAG, "Touch display is not initialized");
        }
    }

    void InitializeCamera() {
        if (ControlledTrial::Enabled()) {
            return;
        }
        // Open camera power
        pca9557_->SetOutputState(2, 0);

        camera_config_t config = {};
        config.ledc_channel = LEDC_CHANNEL_2;
        config.ledc_timer = LEDC_TIMER_2;
        config.pin_d0 = CAMERA_PIN_D0;
        config.pin_d1 = CAMERA_PIN_D1;
        config.pin_d2 = CAMERA_PIN_D2;
        config.pin_d3 = CAMERA_PIN_D3;
        config.pin_d4 = CAMERA_PIN_D4;
        config.pin_d5 = CAMERA_PIN_D5;
        config.pin_d6 = CAMERA_PIN_D6;
        config.pin_d7 = CAMERA_PIN_D7;
        config.pin_xclk = CAMERA_PIN_XCLK;
        config.pin_pclk = CAMERA_PIN_PCLK;
        config.pin_vsync = CAMERA_PIN_VSYNC;
        config.pin_href = CAMERA_PIN_HREF;
        config.pin_sccb_sda = -1;
        config.pin_sccb_scl = CAMERA_PIN_SIOC;
        config.sccb_i2c_port = 1;
        config.pin_pwdn = CAMERA_PIN_PWDN;
        config.pin_reset = CAMERA_PIN_RESET;
        config.xclk_freq_hz = XCLK_FREQ_HZ;
        config.pixel_format = PIXFORMAT_RGB565;
        config.frame_size = FRAMESIZE_QVGA;
        config.jpeg_quality = 12;
        config.fb_count = 1;
        config.fb_location = CAMERA_FB_IN_PSRAM;
        config.grab_mode = CAMERA_GRAB_WHEN_EMPTY;

        camera_ = new Esp32Camera(config);
    }

    void InitializeTools() {
        if (ControlledTrial::Enabled()) {
            return;
        }
        auto& mcp_server = McpServer::GetInstance();
        mcp_server.AddTool("self.system.reconfigure_wifi",
                           "End this conversation and enter WiFi configuration mode.\n"
                           "**CAUTION** You must ask the user to confirm this action.",
                           PropertyList(), [this](const PropertyList& properties) {
                               EnterWifiConfigMode();
                               return true;
                           });

        // Allow switching between press-to-talk (长按说话) and click-to-talk (单击唤醒)
        press_to_talk_tool_ = new PressToTalkMcpTool();
        press_to_talk_tool_->Initialize();

#ifndef CONFIG_USE_EMOTE_MESSAGE_STYLE
        display_->SetPreviewCallback([this](bool showing) {
            if (live_face_)
                live_face_->SetPreviewCovering(showing);
        });
        mcp_server.AddTool(
            "self.screen.peekaboo",
            "Play peekaboo on the home screen. XiaoZhi covers its eyes, then pops out when "
            "the child taps, says a reveal phrase, or after a short wait. Use when the user "
            "asks to play 藏猫猫 / 躲猫猫 / peekaboo.",
            PropertyList(), [this](const PropertyList& properties) {
                (void)properties;
                if (live_face_)
                    live_face_->RequestPeekaboo();
                return true;
            });
        mcp_server.AddTool(
            "self.screen.play_action",
            "Play a short home-screen action. action may be clap, hands_up, nod, spin, "
            "wave_hello, wave_bye, laugh, surprise, pout, yawn, kiss, shy, eat, dance, or hiccup.",
            PropertyList({Property("action", kPropertyTypeString)}),
            [this](const PropertyList& properties) {
                if (!live_face_)
                    return false;
                const auto action = LiveFaceLogic::MatchActionName(
                    properties["action"].value<std::string>().c_str());
                if (action == LiveFaceLogic::Action::None)
                    return false;
                live_face_->RequestAction(action);
                return true;
            });
        mcp_server.AddTool(
            "self.screen.reward_star",
            "Light one reward star on the home screen. Optional color: 红橙黄绿蓝紫粉.",
            PropertyList({Property("color", kPropertyTypeString, std::string(""))}),
            [this](const PropertyList& properties) {
                if (!live_face_)
                    return false;
                live_face_->RequestStar(LiveFaceLogic::MatchStarColor(
                    properties["color"].value<std::string>().c_str()));
                return true;
            });
        mcp_server.AddTool("self.screen.rainbow", "Show the home-screen rainbow reward.",
                           PropertyList(), [this](const PropertyList& properties) {
                               (void)properties;
                               if (!live_face_)
                                   return false;
                               live_face_->RequestRainbow();
                               return true;
                           });
        mcp_server.AddTool(
            "self.toy.open",
            "Open one toy-shelf game from the home screen. name is 泡泡, 滚球, 小木琴, 涂鸦, "
            "音乐盒, 动物, 交通, 点点点, 拼图, 时钟, or 积木.",
            PropertyList({Property("name", kPropertyTypeString)}),
            [this](const PropertyList& properties) {
                if (!toy_shelf_ || toy_shelf_->IsVisible() || toy_shelf_->AnyPlayVisible())
                    return false;
                const auto toy =
                    LiveFaceLogic::MatchToy(properties["name"].value<std::string>().c_str());
                if (toy == LiveFaceLogic::ToyId::None)
                    return false;
                toy_shelf_->RequestLaunch(toy);
                return true;
            });
#endif
    }

public:
    LichuangDevBoard() : boot_button_(BOOT_BUTTON_GPIO) {
        InitializeI2c();
        InitializeSpi();
        InitializeSt7789Display();
        InitializeTouch();
        InitializeButtons();
        InitializeCamera();
        InitializeTools();

        GetBacklight()->RestoreBrightness();
    }

    virtual AudioCodec* GetAudioCodec() override {
        static CustomAudioCodec audio_codec(i2c_bus_, pca9557_);
        return &audio_codec;
    }

    virtual Display* GetDisplay() override { return display_; }

    virtual Backlight* GetBacklight() override {
        static PwmBacklight backlight(DISPLAY_BACKLIGHT_PIN, DISPLAY_BACKLIGHT_OUTPUT_INVERT);
        return &backlight;
    }

    virtual Camera* GetCamera() override { return camera_; }

    void OnSpokenText(const char* role, const char* text) override {
#ifndef CONFIG_USE_EMOTE_MESSAGE_STYLE
        if (role && text && std::strcmp(role, "user") == 0 && toy_shelf_ &&
            !toy_shelf_->IsVisible() && !toy_shelf_->AnyPlayVisible()) {
            const auto toy = LiveFaceLogic::MatchToy(text);
            if (toy != LiveFaceLogic::ToyId::None) {
                toy_shelf_->RequestLaunch(toy);
                return;
            }
        }
        if (live_face_)
            live_face_->OnSpokenText(role, text);
#else
        (void)role;
        (void)text;
#endif
    }
};

DECLARE_BOARD(LichuangDevBoard);
