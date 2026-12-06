# 00 - Hola Mundo en M5StickS3 (Fase 0)

Programa de validación inicial para comprobar el flujo de compilación y carga en **PlatformIO** con la placa **M5StickS3 (ESP32-S3-PICO-1-N8R8, SKU: K150)**.

## ¿Qué valida este programa?
1. **Entorno PlatformIO y Memoria:** Configura los `8 MB Flash QIO` y los `8 MB Octal PSRAM` del SoC `ESP32-S3-PICO-1-N8R8`.
2. **Pantalla LCD (`ST7789P3` 135x240):** Renderiza gráficos sin parpadeos usando doble buffer (`M5Canvas`) en modo horizontal (`240x135`).
3. **Gestión de Energía (`M5PM1`):** Muestra en la esquina superior derecha el porcentaje de carga y el voltaje en tiempo real de la batería interna.
4. **Botones Físicos:**
   - **`BtnA` (Frontal grande - `GPIO 11`):** Incrementa el contador en pantalla.
   - **`BtnB` (Lateral derecho - `GPIO 12`):** Cambia el tema de color de la interfaz.
5. **Monitor Serie por USB-C (`USB CDC`):** Imprime las pulsaciones y el estado de la Flash/PSRAM a `115200 baudios`.

---

## Cómo compilar y subir al M5StickS3

Desde una terminal dentro de la carpeta `00-hola-mundo-sticks3`:

```bash
# 1. Solo compilar para verificar que todo está en orden
pio run

# 2. Compilar y subir al M5StickS3 conectado por USB-C
pio run -t upload

# 3. Abrir el Monitor Serie para ver los mensajes
pio device monitor
```

> **Nota sobre el Modo Descarga en el M5StickS3:**
> Si es la primera vez que lo programas desde PlatformIO o tenía otro firmware que desactivó el puerto USB nativo, mantén pulsado el **botón lateral de encendido (izquierdo)** durante **2-3 segundos** con el cable USB conectado hasta que el **LED verde interno empiece a parpadear**. En ese momento ya está en *Download Mode* y listo para recibir `pio run -t upload`.
