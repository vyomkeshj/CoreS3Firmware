/* OpenAI realtime communication test

   This example code is in the Public Domain (or CC0 licensed, at your option.)

   Unless required by applicable law or agreed to in writing, this
   software is distributed on an "AS IS" BASIS, WITHOUT WARRANTIES OR
   CONDITIONS OF ANY KIND, either express or implied.
*/

#include <esp_wifi.h>
#include <esp_event.h>
#include <esp_log.h>
#include <esp_system.h>
#include <nvs_flash.h>
#include <sys/param.h>
#include "argtable3/argtable3.h"
#include "esp_console.h"
#include "esp_webrtc.h"
#include "media_lib_adapter.h"
#include "media_lib_os.h"
#include "esp_timer.h"
#include "esp_cpu.h"
#include "common.h"
#include "esp_capture.h"
#include "esp_sntp.h"
#include <time.h>
#include <sys/time.h>

#include <M5Unified.h>
// If you use ModuleDisplay, write this.
#include <M5ModuleDisplay.h>

// If you use ModuleRCA, write this.
// #include <M5ModuleRCA.h>

// If you use Unit LCD, write this.
#include <M5UnitLCD.h>

// Forward declarations
static void sync_time_with_ntp(void);
static void measure_enable(bool enable) { (void)enable; }

static int start_chat(int argc, char **argv)
{
    start_webrtc();
    return 0;
}

static void stop_task(void *arg)
{
    stop_webrtc();
    media_lib_thread_destroy(NULL);
}

static void start_task(void *arg)
{
    sync_time_with_ntp();
    start_webrtc();
    media_lib_thread_destroy(NULL);
}

static int stop_chat(int argc, char **argv)
{
    media_lib_thread_create_from_scheduler(NULL, "stop", stop_task, NULL);
    return 0;
}

static int assert_cli(int argc, char **argv)
{
    *(int *)0 = 0;
    return 0;
}

static int sys_cli(int argc, char **argv)
{
    sys_state_show();
    return 0;
}

static int wifi_cli(int argc, char **argv)
{
    if (argc < 1) {
        return -1;
    }
    char *ssid = argv[1];
    char *password = argc > 2 ? argv[2] : NULL;
    return network_connect_wifi(ssid, password);
}

static int measure_cli(int argc, char **argv)
{
    measure_enable(true);
    media_lib_thread_sleep(1500);
    measure_enable(false);
    return 0;
}

static int rec2play_cli(int argc, char **argv)
{
    test_capture_to_player();
    return 0;
}

static int text_cli(int argc, char **argv)
{
    if (argc > 1) {
        openai_send_text(argv[1]);
    }
    return 0;
}

static int init_console()
{
    esp_console_repl_t *repl = NULL;
    esp_console_repl_config_t repl_config = ESP_CONSOLE_REPL_CONFIG_DEFAULT();
    repl_config.prompt = "esp>";
    repl_config.task_stack_size = 10 * 1024;
    repl_config.task_priority = 22;
    repl_config.max_cmdline_length = 1024;
    // install console REPL environment
#if CONFIG_ESP_CONSOLE_UART
    esp_console_dev_uart_config_t uart_config = ESP_CONSOLE_DEV_UART_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_console_new_repl_uart(&uart_config, &repl_config, &repl));
#elif CONFIG_ESP_CONSOLE_USB_CDC
    esp_console_dev_usb_cdc_config_t cdc_config = ESP_CONSOLE_DEV_CDC_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_console_new_repl_usb_cdc(&cdc_config, &repl_config, &repl));
#elif CONFIG_ESP_CONSOLE_USB_SERIAL_JTAG
    esp_console_dev_usb_serial_jtag_config_t usbjtag_config = ESP_CONSOLE_DEV_USB_SERIAL_JTAG_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_console_new_repl_usb_serial_jtag(&usbjtag_config, &repl_config, &repl));
#endif
    esp_console_cmd_t cmds[] = {
        {
            .command = "start",
            .help = "Start OpenAI realtime communication\r\n",
            .func = start_chat,
        },
        {
            .command = "stop",
            .help = "Stop chat\n",
            .func = stop_chat,
        },
        {
            .command = "i",
            .help = "Show system status\r\n",
            .func = sys_cli,
        },
        {
            .command = "assert",
            .help = "Assert system\r\n",
            .func = assert_cli,
        },
        {
            .command = "wifi",
            .help = "wifi ssid psw\r\n",
            .func = wifi_cli,
        },
        {
            .command = "m",
            .help = "measure system loading\r\n",
            .func = measure_cli,
        },
        {
            .command = "text",
            .help = "Send text message\r\n",
            .func = text_cli,
        },
        {
            .command = "rec2play",
            .help = "Play recorded voice\r\n",
            .func = rec2play_cli,
        },
    };
    for (int i = 0; i < sizeof(cmds) / sizeof(cmds[0]); i++) {
        ESP_ERROR_CHECK(esp_console_cmd_register(&cmds[i]));
    }
    ESP_ERROR_CHECK(esp_console_start_repl(repl));
    return 0;
}

static void thread_scheduler(const char *thread_name, media_lib_thread_cfg_t *schedule_cfg)
{
    if (strcmp(thread_name, "venc_0") == 0) {
        // For H264 may need huge stack if use hardware encoder can set it to small value
        schedule_cfg->priority = 10;
#if CONFIG_IDF_TARGET_ESP32S3
        schedule_cfg->stack_size = 20 * 1024;
#endif
    }
#ifdef WEBRTC_SUPPORT_OPUS
    else if (strcmp(thread_name, "aenc_0") == 0) {
        // For OPUS encoder it need huge stack, when use G711 can set it to small value
        schedule_cfg->stack_size = 40 * 1024;
        schedule_cfg->priority = 10;
        schedule_cfg->core_id = 1;
    } else if (strcmp(thread_name, "buffer_in") == 0) {
        schedule_cfg->stack_size = 6 * 1024;
        schedule_cfg->priority = 10;
        schedule_cfg->core_id = 0;
    }
#endif
    else if (strcmp(thread_name, "AUD_SRC") == 0) {
 #ifdef WEBRTC_SUPPORT_OPUS
        schedule_cfg->stack_size = 40 * 1024;
#endif
        schedule_cfg->priority = 15;
    } else if (strcmp(thread_name, "pc_task") == 0) {
        schedule_cfg->stack_size = 25 * 1024;
        schedule_cfg->priority = 18;
        schedule_cfg->core_id = 1;
    } else if (strcmp(thread_name, "pc_send") == 0) {
        schedule_cfg->stack_size = 4 * 1024;
        schedule_cfg->priority = 15;
        schedule_cfg->core_id = 1;
    } else if (strcmp(thread_name, "Adec") == 0) {
        schedule_cfg->stack_size = 40 * 1024;
        schedule_cfg->priority = 15;
        schedule_cfg->core_id = 0;
    }else if (strcmp(thread_name, "ARender") == 0) {
        schedule_cfg->priority = 20;
    }
    if (strcmp(thread_name, "start") == 0) {
        schedule_cfg->stack_size = 6 * 1024;
    }
}

static void capture_scheduler(const char *name, esp_capture_thread_schedule_cfg_t *schedule_cfg)
{
    media_lib_thread_cfg_t cfg = {};
    cfg.stack_size = schedule_cfg->stack_size;
    cfg.priority = schedule_cfg->priority;
    cfg.core_id = schedule_cfg->core_id;
    schedule_cfg->stack_in_ext = true;
    thread_scheduler(name, &cfg);
    schedule_cfg->stack_size = cfg.stack_size;
    schedule_cfg->priority = cfg.priority;
    schedule_cfg->core_id = cfg.core_id;
}

static void sync_time_with_ntp(void)
{
    ESP_LOGI("TIME_SYNC", "Initializing SNTP");
    esp_sntp_setoperatingmode(SNTP_OPMODE_POLL);
    esp_sntp_setservername(0, "pool.ntp.org");
    esp_sntp_setservername(1, "time.nist.gov");
    esp_sntp_init();

    // Wait for time to be set
    time_t now = 0;
    struct tm timeinfo = { 0 };
    int retry = 0;
    const int retry_count = 15;

    while (sntp_get_sync_status() == SNTP_SYNC_STATUS_RESET && ++retry < retry_count) {
        ESP_LOGI("TIME_SYNC", "Waiting for system time to be set... (%d/%d)", retry, retry_count);
        vTaskDelay(2000 / portTICK_PERIOD_MS);
    }

    time(&now);
    localtime_r(&now, &timeinfo);
    ESP_LOGI("TIME_SYNC", "Time synchronized: %s", asctime(&timeinfo));
}

static int network_event_handler(bool connected)
{
    // Run async so that not block wifi event callback
    if (connected) {
        media_lib_thread_create_from_scheduler(NULL, "start", start_task, NULL);
    } else {
        media_lib_thread_create_from_scheduler(NULL, "stop", stop_task, NULL);
    }
    return 0;
}


constexpr std::uint8_t aw88298_i2c_addr = 0x36;
constexpr std::uint8_t es7210_i2c_addr = 0x40;
constexpr std::uint8_t aw9523_i2c_addr = 0x58;

static void aw88298_write_reg(std::uint8_t reg, std::uint16_t value)
{
  value = __builtin_bswap16(value);
  M5.In_I2C.writeRegister(aw88298_i2c_addr, reg, (const std::uint8_t*)&value, 2, 400000);
}

static void es7210_write_reg(std::uint8_t reg, std::uint8_t value)
{
  M5.In_I2C.writeRegister(es7210_i2c_addr, reg, &value, 1, 400000);
}

static void initialize_speaker_cores3()
{
  M5.In_I2C.bitOn(aw9523_i2c_addr, 0x02, 0b00000100, 400000);

  aw88298_write_reg( 0x61, 0x0673 );  // boost mode disabled 
  aw88298_write_reg( 0x04, 0x4040 );  // I2SEN=1 AMPPD=0 PWDN=0
  aw88298_write_reg( 0x05, 0x0008 );  // RMSE=0 HAGCE=0 HDCCE=0 HMUTE=0
  aw88298_write_reg( 0x06, 0x14C0 );  // INPLEV=0 (not attenuated), I2SRXEN=1 (enable), CHSEL=01 (left), I2SMD=00 (Philips Standard I2S), I2SFS=00 (16bit), I2SBCK=00 (32*fs), I2SSR=0000 (8kHz)
  aw88298_write_reg( 0x0C, 0x0064 );  // volume setting (full volume)
}

static void initialize_microphone_cores3()
{
  es7210_write_reg(0x00, 0xFF); // RESET_CTL
  struct __attribute__((packed)) reg_data_t
  {
    uint8_t reg;
    uint8_t value;
  };
  
  static constexpr reg_data_t data[] =
  {
    { 0x00, 0x41 }, // RESET_CTL
    { 0x01, 0x1f }, // CLK_ON_OFF
    { 0x06, 0x00 }, // DIGITAL_PDN
    { 0x07, 0x20 }, // ADC_OSR
    { 0x08, 0x10 }, // MODE_CFG
    { 0x09, 0x30 }, // TCT0_CHPINI
    { 0x0A, 0x30 }, // TCT1_CHPINI
    { 0x20, 0x0a }, // ADC34_HPF2
    { 0x21, 0x2a }, // ADC34_HPF1
    { 0x22, 0x0a }, // ADC12_HPF2
    { 0x23, 0x2a }, // ADC12_HPF1
    { 0x02, 0xC1 },
    { 0x04, 0x01 },
    { 0x05, 0x00 },
    { 0x11, 0x60 },
    { 0x40, 0x42 }, // ANALOG_SYS
    { 0x41, 0x70 }, // MICBIAS12
    { 0x42, 0x70 }, // MICBIAS34
    { 0x43, 0x1B }, // MIC1_GAIN
    { 0x44, 0x1B }, // MIC2_GAIN
    { 0x45, 0x00 }, // MIC3_GAIN
    { 0x46, 0x00 }, // MIC4_GAIN
    { 0x47, 0x00 }, // MIC1_LP
    { 0x48, 0x00 }, // MIC2_LP
    { 0x49, 0x00 }, // MIC3_LP
    { 0x4A, 0x00 }, // MIC4_LP
    { 0x4B, 0x00 }, // MIC12_PDN
    { 0x4C, 0xFF }, // MIC34_PDN
    { 0x01, 0x14 }, // CLK_ON_OFF
  };
  for (auto& d: data)
  {
    es7210_write_reg(d.reg, d.value);
  }
}

extern "C" void app_main(void)
{
    esp_log_level_set("*", ESP_LOG_INFO);

    auto cfg = M5.config();

    // If you want to play sound from ATOMIC Speaker, write this
    // cfg.external_speaker.atomic_spk     = true;
    // cfg.external_speaker.module_display = false;
  
  
    M5.begin(cfg);
        M5.Speaker.setVolume(64);
        M5.Speaker.setAllChannelVolume(255);
        M5.Speaker.setChannelVolume(0, 255);

    // M5.Speaker.begin();

    auto count = 20;
    // while (--count > 0) {
    //     M5.Display.println("SOUND TEST");
    //     M5.Speaker.setVolume(64);
    //     M5.Speaker.setAllChannelVolume(255);
    //     M5.Speaker.setChannelVolume(0, 255);
    //     M5.Speaker.tone(2000, 100);
      
    //     M5.delay(100);
    //     M5.Speaker.tone(1000, 100);
      
    //     M5.delay(100);
    //     // M5.Speaker.stop();
    // }      
    initialize_speaker_cores3();
    initialize_microphone_cores3();
    media_lib_add_default_adapter();
    esp_capture_set_thread_scheduler(capture_scheduler);
    media_lib_thread_set_schedule_cb(thread_scheduler);
    init_board();
    media_sys_buildup();
    init_console();
    network_init(WIFI_SSID, WIFI_PASSWORD, network_event_handler);
    while (1) {
        media_lib_thread_sleep(2000);
        query_webrtc();
    }
}
