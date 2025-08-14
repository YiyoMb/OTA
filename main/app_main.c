/*
 * 🎉 DETECTOR DE MOVIMIENTO IoT - ¡CONFIGURACIÓN FINAL!
 * ✅ LED: GPIO 25 (confirmado funcionando)
 * ✅ PIR: GPIO 12 (¡encontrado detectando movimiento!)
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/gpio.h"
#include "esp_log.h"
#include "esp_system.h"
#include "esp_timer.h"

static const char *TAG = "DETECTOR_FINAL";

// ✅ CONFIGURACIÓN FINAL CONFIRMADA
#define PIN_LED GPIO_NUM_25   // LED verde en el breadboard
#define PIN_PIR GPIO_NUM_12   // Sensor PIR - detecta movimiento

void app_main(void)
{
    ESP_LOGI(TAG, "🎉 === DETECTOR DE MOVIMIENTO IoT ===");
    ESP_LOGI(TAG, "🎯 ¡CONFIGURACIÓN ENCONTRADA!");
    ESP_LOGI(TAG, "✅ LED: GPIO %d", PIN_LED);
    ESP_LOGI(TAG, "✅ PIR: GPIO %d", PIN_PIR);
    ESP_LOGI(TAG, "========================================");
    
    // ===== CONFIGURAR LED =====
    gpio_config_t led_config = {
        .pin_bit_mask = (1ULL << PIN_LED),
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE
    };
    gpio_config(&led_config);
    gpio_set_level(PIN_LED, 0); // Apagar LED inicialmente
    
    ESP_LOGI(TAG, "✅ LED configurado en GPIO %d", PIN_LED);
    
    // ===== CONFIGURAR SENSOR PIR =====
    gpio_config_t pir_config = {
        .pin_bit_mask = (1ULL << PIN_PIR),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,  // Sin pull-down 
        .intr_type = GPIO_INTR_DISABLE
    };
    gpio_config(&pir_config);
    
    ESP_LOGI(TAG, "✅ PIR configurado en GPIO %d", PIN_PIR);
    
    // ===== TEST DE CONFIRMACIÓN =====
    ESP_LOGI(TAG, "");
    ESP_LOGI(TAG, "🧪 Test de confirmación...");
    
    // Parpadear LED para confirmar funcionamiento
    for (int i = 0; i < 5; i++) {
        gpio_set_level(PIN_LED, 1);
        vTaskDelay(pdMS_TO_TICKS(200));
        gpio_set_level(PIN_LED, 0);
        vTaskDelay(pdMS_TO_TICKS(200));
    }
    
    ESP_LOGI(TAG, "💡 LED funcionando correctamente");
    
    // ===== CONFIGURACIÓN DEL SISTEMA =====
    ESP_LOGI(TAG, "");
    ESP_LOGI(TAG, "⚙️  Configuración del sistema:");
    ESP_LOGI(TAG, "   🔴 LED se enciende al detectar movimiento");
    ESP_LOGI(TAG, "   ⏰ LED permanece encendido 3 segundos");
    ESP_LOGI(TAG, "   🔄 Sistema listo para nueva detección");
    ESP_LOGI(TAG, "");
    ESP_LOGI(TAG, "🚀 ¡SISTEMA FUNCIONANDO!");
    ESP_LOGI(TAG, "🚶 Mueve tu mano frente al sensor PIR...");
    ESP_LOGI(TAG, "========================================");
    
    // ===== VARIABLES PARA EL FUNCIONAMIENTO =====
    bool movimiento_detectado = false;
    int64_t tiempo_deteccion = 0;
    const int LED_ON_TIME_MS = 3000;  // 3 segundos
    int contador_detecciones = 0;
    
    // ===== BUCLE PRINCIPAL DEL DETECTOR =====
    while (1) {
        // Leer estado del sensor PIR
        int estado_pir = gpio_get_level(PIN_PIR);
        
        // ¿Se detectó movimiento nuevo?
        if (estado_pir == 1 && !movimiento_detectado) {
            // ¡Movimiento detectado!
            movimiento_detectado = true;
            tiempo_deteccion = esp_timer_get_time() / 1000; // Tiempo en ms
            contador_detecciones++;
            
            // Encender LED
            gpio_set_level(PIN_LED, 1);
            
            // Mostrar información en el monitor
            ESP_LOGI(TAG, "🚶 ¡MOVIMIENTO #%d DETECTADO!", contador_detecciones);
            ESP_LOGI(TAG, "💡 LED encendido");
            ESP_LOGI(TAG, "⏰ Tiempo: %lld ms desde inicio", tiempo_deteccion);
            ESP_LOGI(TAG, "🕐 LED se apagará en %d segundos", LED_ON_TIME_MS/1000);
        }
        
        // ¿Ya no hay movimiento?
        if (estado_pir == 0 && movimiento_detectado) {
            ESP_LOGI(TAG, "✅ Movimiento terminado");
        }
        
        // ¿Apagar LED después del tiempo configurado?
        if (movimiento_detectado) {
            int64_t tiempo_actual = esp_timer_get_time() / 1000;
            if (tiempo_actual - tiempo_deteccion > LED_ON_TIME_MS) {
                // Apagar LED
                gpio_set_level(PIN_LED, 0);
                movimiento_detectado = false;
                
                ESP_LOGI(TAG, "💡 LED apagado automáticamente");
                ESP_LOGI(TAG, "🔍 Listo para detectar nuevo movimiento...");
                ESP_LOGI(TAG, "----------------------------------------");
            }
        }
        
        // Pausa pequeña para no saturar el sistema
        vTaskDelay(pdMS_TO_TICKS(100)); // Leer cada 100ms
    }
}