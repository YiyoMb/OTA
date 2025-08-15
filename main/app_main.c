

#include <stdio.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_system.h"
#include "esp_event.h"
#include "esp_log.h"
#include "esp_ota_ops.h"
#include "esp_https_ota.h"
#include "esp_wifi.h"
#include "esp_crt_bundle.h"
#include "nvs_flash.h"
#include "driver/gpio.h"
#include "esp_timer.h"
#include "esp_netif.h"
#include "esp_app_desc.h"

static const char *TAG = "YiyoMb_DETECTOR_OTA";

// ===== CONFIGURACIÓN =====
#define PIN_LED GPIO_NUM_25
#define PIN_PIR GPIO_NUM_12

// ===== WIFI =====
#define WIFI_SSID      "IZZI-E100"
#define WIFI_PASS      "1a2b3c4d"

// ===== GITHUB OTA =====
#define GITHUB_OTA_URL "https://github.com/Yiyomb/OTA/releases/latest/download/esp32-detector-ota.bin"

// Variables globales
static int detector_activo = 1;
static int contador_detecciones = 0;
static volatile bool ota_in_progress = false;
static const char* current_version = "v1.0.3";

// ===== CONFIGURAR WIFI =====
static void wifi_event_handler(void* arg, esp_event_base_t event_base, int32_t event_id, void* event_data)
{
    if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_START) {
        esp_wifi_connect();
    } else if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_DISCONNECTED) {
        ESP_LOGI(TAG, "🔄 Reintentando WiFi...");
        esp_wifi_connect();
    } else if (event_base == IP_EVENT && event_id == IP_EVENT_STA_GOT_IP) {
        ip_event_got_ip_t* event = (ip_event_got_ip_t*) event_data;
        ESP_LOGI(TAG, "✅ WiFi conectado! IP: " IPSTR, IP2STR(&event->ip_info.ip));
    }
}

void wifi_init_yiyomb(void)
{
    esp_netif_create_default_wifi_sta();

    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));

    esp_event_handler_instance_t instance_any_id;
    esp_event_handler_instance_t instance_got_ip;
    ESP_ERROR_CHECK(esp_event_handler_instance_register(WIFI_EVENT,
                                                        ESP_EVENT_ANY_ID,
                                                        &wifi_event_handler,
                                                        NULL,
                                                        &instance_any_id));
    ESP_ERROR_CHECK(esp_event_handler_instance_register(IP_EVENT,
                                                        IP_EVENT_STA_GOT_IP,
                                                        &wifi_event_handler,
                                                        NULL,
                                                        &instance_got_ip));

    wifi_config_t wifi_config = {
        .sta = {
            .ssid = WIFI_SSID,
            .password = WIFI_PASS,
            .threshold.authmode = WIFI_AUTH_WPA2_PSK,
        },
    };
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &wifi_config));
    ESP_ERROR_CHECK(esp_wifi_start());

    esp_wifi_set_ps(WIFI_PS_NONE);

    ESP_LOGI(TAG, "🔌 WiFi configurado para: %s", WIFI_SSID);
}

static void ota_task(void *arg)
{
    esp_http_client_config_t http_cfg = {
        .url = GITHUB_OTA_URL,
        .crt_bundle_attach = esp_crt_bundle_attach,
        .keep_alive_enable = true,
        .buffer_size_tx = 2048,
        .buffer_size = 2048,
    };

    for (;;) {
        if (ota_in_progress) {
            vTaskDelay(pdMS_TO_TICKS(5000));
            continue;
        }

        ota_in_progress = true;
        ESP_LOGI(TAG, "🔄 === VERIFICANDO ACTUALIZACIÓN YIYOMB ===");
        ESP_LOGI(TAG, "📦 URL: %s", GITHUB_OTA_URL);
        ESP_LOGI(TAG, "📌 Versión actual: %s", current_version);

        esp_https_ota_config_t ota_cfg = { .http_config = &http_cfg };
        esp_https_ota_handle_t handle = NULL;

        esp_err_t err = esp_https_ota_begin(&ota_cfg, &handle);
        if (err != ESP_OK) {
            ESP_LOGE(TAG, "❌ OTA begin falló: %s", esp_err_to_name(err));
            ota_in_progress = false;
            vTaskDelay(pdMS_TO_TICKS(30 * 1000));
                continue;
        }

        ESP_LOGI(TAG, "✅ Conexión a GitHub exitosa!");

        esp_app_desc_t new_desc;
        err = esp_https_ota_get_img_desc(handle, &new_desc);
        if (err != ESP_OK) {
            ESP_LOGE(TAG, "❌ No pude leer descripción remota: %s", esp_err_to_name(err));
            esp_https_ota_abort(handle);
            ota_in_progress = false;
            vTaskDelay(pdMS_TO_TICKS(30 * 1000));             continue;
        }

        const esp_app_desc_t *running = esp_app_get_description();
        ESP_LOGI(TAG, "📋 Versión actual: %s", running->version);
        ESP_LOGI(TAG, "📋 Versión remota: %s", new_desc.version);

        if (strncmp(new_desc.version, running->version, sizeof(new_desc.version)) == 0) {
            ESP_LOGI(TAG, "✅ Ya tengo la misma versión (%s). No actualizo.", running->version);
            esp_https_ota_abort(handle);
            ota_in_progress = false;
vTaskDelay(pdMS_TO_TICKS(30 * 1000));
            continue;
        }

        ESP_LOGI(TAG, "🚀 Nueva versión disponible! Descargando...");

        while (1) {
            err = esp_https_ota_perform(handle);
            if (err != ESP_ERR_HTTPS_OTA_IN_PROGRESS) break;
            ESP_LOGI(TAG, "📥 Descargando firmware...");
            vTaskDelay(pdMS_TO_TICKS(1000));
        }

        if (err == ESP_OK && esp_https_ota_is_complete_data_received(handle)) {
            err = esp_https_ota_finish(handle);
            if (err == ESP_OK) {
                ESP_LOGI(TAG, "🎉 ¡OTA COMPLETADO EXITOSAMENTE!");
                ESP_LOGI(TAG, "🔄 Reiniciando en 3 segundos...");
                vTaskDelay(pdMS_TO_TICKS(3000));
                esp_restart();
            } else {
                ESP_LOGE(TAG, "❌ OTA finish falló: %s", esp_err_to_name(err));
            }
        } else {
            ESP_LOGE(TAG, "❌ OTA perform incompleto: %s", esp_err_to_name(err));
            esp_https_ota_abort(handle);
        }

        ota_in_progress = false;
vTaskDelay(pdMS_TO_TICKS(30 * 1000));
    }
}

// ===== DETECTOR DE MOVIMIENTO =====
static void detector_task(void *arg)
{
    ESP_LOGI(TAG, "🚀 Detector Yiyomb iniciado");

    // Configurar LED
    gpio_config_t led_config = {
        .pin_bit_mask = (1ULL << PIN_LED),
        .mode = GPIO_MODE_OUTPUT,
    };
    gpio_config(&led_config);

    // Configurar PIR
    gpio_config_t pir_config = {
        .pin_bit_mask = (1ULL << PIN_PIR),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
    };
    gpio_config(&pir_config);

    gpio_set_level(PIN_LED, 0);

    // Variables del detector
    bool movimiento_detectado = false;
    int64_t tiempo_deteccion = 0;
    const int LED_ON_TIME_MS = 3000;

    ESP_LOGI(TAG, "✅ Hardware configurado - Esperando movimientos...");

    while (1) {
        // ✅ No leer durante OTA (como el código exitoso)
        if (ota_in_progress) {
            vTaskDelay(pdMS_TO_TICKS(2000));
            continue;
        }

        if (!detector_activo) {
            vTaskDelay(pdMS_TO_TICKS(1000));
            continue;
        }

        int estado_pir = gpio_get_level(PIN_PIR);

        if (estado_pir == 1 && !movimiento_detectado) {
            movimiento_detectado = true;
            tiempo_deteccion = esp_timer_get_time() / 1000;
            contador_detecciones++;

            gpio_set_level(PIN_LED, 1);
            ESP_LOGI(TAG, "🚶 ¡MOVIMIENTO #%d DETECTADO!, Hola", contador_detecciones);
        }

        if (estado_pir == 0 && movimiento_detectado) {
            ESP_LOGI(TAG, "✅ Fin de movimiento");
        }

        if (movimiento_detectado) {
            int64_t tiempo_actual = esp_timer_get_time() / 1000;
            if (tiempo_actual - tiempo_deteccion > LED_ON_TIME_MS) {
                gpio_set_level(PIN_LED, 0);
                movimiento_detectado = false;
                ESP_LOGI(TAG, "💡 LED apagado - Listo para nuevo movimiento");
            }
        }

        vTaskDelay(pdMS_TO_TICKS(100));
    }
}

static void mark_app_valid_if_pending(void)
{
    const esp_partition_t *running = esp_ota_get_running_partition();
    esp_ota_img_states_t state;
    if (esp_ota_get_state_partition(running, &state) == ESP_OK)
    {
        if (state == ESP_OTA_IMG_PENDING_VERIFY)
        {
            esp_err_t ok = esp_ota_mark_app_valid_cancel_rollback();
            ESP_LOGI(TAG, "✅ Validando nueva app y cancelando rollback: %s",
                     ok == ESP_OK ? "OK" : esp_err_to_name(ok));
        }
    }
}

// ===== TAREA DE ESTADÍSTICAS =====
static void estadisticas_task(void *arg)
{
    int contador_horas = 0;

    while (1) {
        vTaskDelay(pdMS_TO_TICKS(3600000));
        contador_horas++;

        ESP_LOGI(TAG, "📊 === ESTADÍSTICAS HORA %d ===", contador_horas);
        ESP_LOGI(TAG, "🚶 Detecciones: %d", contador_detecciones);
        ESP_LOGI(TAG, "📌 Versión: %s", current_version);
        ESP_LOGI(TAG, "💾 Memoria libre: %d bytes", esp_get_free_heap_size());
        ESP_LOGI(TAG, "🔄 OTA en progreso: %s", ota_in_progress ? "Sí" : "No");
        ESP_LOGI(TAG, "==============================");
    }
}

// ===== FUNCIÓN PRINCIPAL =====
void app_main(void)
{
    ESP_LOGI(TAG, "🚀 =======================================");
    ESP_LOGI(TAG, "🚀 === DETECTOR YIYOMB + OTA ===");
    ESP_LOGI(TAG, "🚀 =======================================");
    ESP_LOGI(TAG, "👤 Usuario: Yiyomb");
    ESP_LOGI(TAG, "📦 Repositorio: esp32-detector-ota");
    ESP_LOGI(TAG, "🔗 URL: %s", GITHUB_OTA_URL);
    ESP_LOGI(TAG, "📌 Versión: %s", current_version);
    ESP_LOGI(TAG, "🔧 SSL: esp_crt_bundle (compatible)");
    ESP_LOGI(TAG, "=======================================");

    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        err = nvs_flash_init();
    }
    ESP_ERROR_CHECK(err);
    ESP_LOGI(TAG, "✅ NVS inicializado");

    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    ESP_LOGI(TAG, "✅ Stack de red inicializado");

    wifi_init_yiyomb();

    ESP_LOGI(TAG, "⏳ Esperando conexión WiFi (10 segundos)...");
    vTaskDelay(pdMS_TO_TICKS(10000));

    mark_app_valid_if_pending();

    // Test LED
    gpio_set_direction(PIN_LED, GPIO_MODE_OUTPUT);
    ESP_LOGI(TAG, "💡 Test LED...");
    for (int i = 0; i < 3; i++) {
        gpio_set_level(PIN_LED, 1);
        vTaskDelay(pdMS_TO_TICKS(200));
        gpio_set_level(PIN_LED, 0);
        vTaskDelay(pdMS_TO_TICKS(200));
    }
    ESP_LOGI(TAG, "✅ Test LED completado");

    ESP_LOGI(TAG, "🚀 Iniciando tareas...");
    xTaskCreate(detector_task, "detector_task", 4096, NULL, 5, NULL);
    xTaskCreate(estadisticas_task, "stats_task", 4096, NULL, 5, NULL);
    xTaskCreate(ota_task, "ota_task", 8192, NULL, 5, NULL);

    ESP_LOGI(TAG, "🎉 ¡SISTEMA YIYOMB INICIADO!");
    ESP_LOGI(TAG, "🚶 Detector PIR: GPIO %d", PIN_PIR);
    ESP_LOGI(TAG, "💡 LED: GPIO %d", PIN_LED);
    ESP_LOGI(TAG, "📦 OTA: Verificación automática cada 30 segundos");
    ESP_LOGI(TAG, "=======================================");
}