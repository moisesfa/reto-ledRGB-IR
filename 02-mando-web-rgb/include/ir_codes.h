#pragma once

#include <Arduino.h>

// Tabla fija de los 21 botones del mando real de la bombilla RGB
// ("Practical Series II", NEC estándar, address = 0x00). Es **permanente**:
// el mando de la bombilla es siempre el mismo, así que no hay clonación ni
// reasignación de códigos (NVS).
//
// Los códigos NEC (comando 0x45, 0x47, ...) son los capturados en la Fase 1,
// posición por posición del mando físico (3 columnas x 7 filas).
struct IRButton {
    uint8_t     id;       // 1..21 (orden físico del mando)
    const char* name;     // Etiqueta para la web y la pantalla LCD
    uint32_t    colorHex; // Color representativo 0xRRGGBB para la interfaz
    uint16_t    address;  // Dirección NEC (0x00 en este mando)
    uint8_t     command;  // Byte de comando NEC
};

// Disposición 3 columnas x 7 filas, igual que el mando físico.
constexpr IRButton IR_BUTTONS[] = {
    // Fila 1: encendido y modo de ahorro de energía
    {  1, "On",       0x4ADE80, 0x0000, 0x45 },
    {  2, "Ahorro",   0x94A3B8, 0x0000, 0x46 },
    {  3, "Off",      0xF87171, 0x0000, 0x47 },

    // Fila 2: modo flash (C) y temporizadores
    {  4, "Flash",    0xF43F5E, 0x0000, 0x44 },
    {  5, "Timer24H", 0x60A5FA, 0x0000, 0x40 },
    {  6, "Timer1H",  0x38BDF8, 0x0000, 0x43 },

    // Fila 3: modo suave (S) y animaciones de brillo
    {  7, "Suave",    0x34D399, 0x0000, 0x07 },
    {  8, "Dim+",     0xFBBF24, 0x0000, 0x15 },
    {  9, "Dim-",     0xD97706, 0x0000, 0x09 },

    // Fila 4: colores primarios (letras del mando físico)
    { 10, "R",        0xFF0000, 0x0000, 0x16 },
    { 11, "G",        0x00FF00, 0x0000, 0x19 },
    { 12, "B",        0x0000FF, 0x0000, 0x0D },

    // Filas 5-7: colores predefinidos y modo de iluminación (luz blanca)
    { 13, "Rojo",     0xE53935, 0x0000, 0x0C },
    { 14, "Verde",    0x43A047, 0x0000, 0x18 },
    { 15, "Azul",     0x1E88E5, 0x0000, 0x5E },
    { 16, "Granate",  0x8B0000, 0x0000, 0x08 },
    { 17, "Naranja",  0xFFA500, 0x0000, 0x1C },
    { 18, "Cielo",    0x4FC3F7, 0x0000, 0x5A },
    { 19, "Violeta",  0xC2185B, 0x0000, 0x42 },
    { 20, "Lima",     0x9ACD32, 0x0000, 0x52 },
    { 21, "Blanco",   0xFFF8E7, 0x0000, 0x4A },
};

constexpr size_t IR_BUTTON_COUNT = sizeof(IR_BUTTONS) / sizeof(IR_BUTTONS[0]);

// Devuelve el botón con ese id (1..21) o nullptr si no existe.
inline const IRButton* findButtonById(uint8_t id) {
    for (size_t i = 0; i < IR_BUTTON_COUNT; ++i) {
        if (IR_BUTTONS[i].id == id) {
            return &IR_BUTTONS[i];
        }
    }
    return nullptr;
}

// Devuelve el botón con ese comando NEC o nullptr si no está en la tabla.
inline const IRButton* findButtonByCommand(uint8_t command) {
    for (size_t i = 0; i < IR_BUTTON_COUNT; ++i) {
        if (IR_BUTTONS[i].command == command) {
            return &IR_BUTTONS[i];
        }
    }
    return nullptr;
}

// ---------------------------------------------------------------------------
// Selector local (Fase 3): orden de recorrido de las 21 funciones en la pantalla
// del M5StickS3, agrupadas por uso. `0` = ítem especial "‹ Volver a estado"
// (siempre el último del ciclo). NO altera el orden ni los ids de IR_BUTTONS
// (la web depende de ellos).
constexpr uint8_t SELECTOR_ITEMS[] = {
    // Encendido
    1, 3, 2,
    // Modos (Flash / Suave / Iluminación blanca)
    4, 7, 21,
    // Animaciones de brillo
    8, 9,
    // Temporizadores
    5, 6,
    // Colores (primarios + predefinidos)
    10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20,
    // "‹ Volver a estado"
    0,
};
constexpr size_t SELECTOR_ITEM_COUNT = sizeof(SELECTOR_ITEMS) / sizeof(SELECTOR_ITEMS[0]);

// Índice del ítem "‹ Volver a estado" dentro de SELECTOR_ITEMS.
constexpr size_t SELECTOR_EXIT_INDEX = SELECTOR_ITEM_COUNT - 1;

// Nombre del grupo al que pertenece el índice del selector (para la pantalla).
inline const char* selectorGroupName(size_t index) {
    if (index == SELECTOR_EXIT_INDEX) return "SALIR";
    if (index <= 2)  return "ENCENDIDO";
    if (index <= 5)  return "MODOS";
    if (index <= 7)  return "BRILLO";
    if (index <= 9)  return "TEMPORIZADOR";
    return "COLORES";
}
