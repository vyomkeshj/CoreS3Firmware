/* General settings

   This example code is in the Public Domain (or CC0 licensed, at your option.)

   Unless required by applicable law or agreed to in writing, this
   software is distributed on an "AS IS" BASIS, WITHOUT WARRANTIES OR
   CONDITIONS OF ANY KIND, either express or implied.
*/

#pragma once

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief  Set used board name, see `codec_board` README.md for more details
 */
#if CONFIG_IDF_TARGET_ESP32P4
#define TEST_BOARD_NAME "ESP32_P4_DEV_V14"
#else
#define TEST_BOARD_NAME "M5STACK_CORE_S3"
#endif

/**
 * @brief  If defined will use OPUS codec
 */
#define WEBRTC_SUPPORT_OPUS

/**
 * @brief  Whether enable data channel
 */
#define DATA_CHANNEL_ENABLED (true)

/**
 * @brief  Set WiFi SSID
 */
#define WIFI_SSID "vyom"

/**
 * @brief  Set WiFi password
 */
#define WIFI_PASSWORD "123124124"

/**
 * @brief  Set default playback volume
 * @note   Lower volume to prevent feedback even with AEC - S3_Korvo_V2 has good speakers
 */
#define DEFAULT_PLAYBACK_VOL (95)

/**
 * @brief  OpenAI API Key 
 * @note   Replace with your actual OpenAI API key from https://platform.openai.com/api-keys
 *         The key should start with "sk-" and be much longer than this placeholder
 *         Make sure your OpenAI account has access to the Realtime API
 */
#ifndef OPENAI_API_KEY
#define OPENAI_API_KEY "sk-proj-Oz2RFpLWS62T6fMN3Wqev6futUOJMRuMYNTYOOo4ShCIbe0Pur-OLEf-n5Vfeaj5-fvdMQZmCxT3BlbkFJKt6xymIv8OdLNhZ6M2UTAiGKwdPhVSTAPDUU8NqAQK749H0APh1K1job-McFBhtQwYZs5XFcAAA"
#endif

/**
 * @brief  System prompt for Realtime sessions
 */
#ifndef OPENAI_SYSTEM_PROMPT
#define OPENAI_SYSTEM_PROMPT "Your name is Bubbi, You are the soul of a pink rabbit. You are funny and you crack jokes all the time. Help the user with their questions generously."
#endif

#ifdef __cplusplus
}
#endif
