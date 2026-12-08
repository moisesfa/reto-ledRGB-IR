# Plan de Implementación — Fase 3: Control Local de la Bombilla con BtnA/BtnB

> Proyecto: `02-mando-web-rgb` (M5StickS3, mando IR RGB "Practical Series II" de 21 teclas)
> Estado del plan: **implementado y compilado** (Pasos 3.0–3.4 ✔). Pendiente: validación en hardware (Paso 3.5).

---

## 1. Objetivo

Controlar la bombilla RGB **sin el móvil**, usando la pantalla LCD (135×240) y los
botones físicos `BtnA` (G11) y `BtnB` (G12) del M5StickS3 como transmisor IR.

**Alcance acordado:**
- La **vista de estado actual no cambia** (WiFi, IP, batería, último botón enviado).
- Se añade una **vista SELECTOR** que recorre las 21 funciones del mando.
- `BtnA`/`BtnB` actúan **solo como transmisores**: nada de receptor ni inspector IR
  (descartado para esta fase; puede revisarse como opcional en la Fase 4).
- Sin clonación, sin aprendizaje, sin NVS (la tabla de códigos es fija).

## 2. Diseño de interacción (acordado)

Dos vistas: `STATUS` (la actual) y `SELECTOR`.

### Vista STATUS (sin cambios de diseño)
| Gesto | Acción |
|---|---|
| `BtnA` corto | **Toggle On/Off** de un solo toque (estado "ciego" local: se envía On si el StickS3 cree que está apagada, Off si cree que está encendida) |
| `BtnB` corto | Entra al SELECTOR, arrancando en el **último ítem usado** (nunca en "‹ Volver") |

### Vista SELECTOR (22 ítems: 21 funciones + salida)
| Gesto | Acción |
|---|---|
| `BtnA` corto | Ejecuta el ítem: función → envía por IR; "‹ Volver a estado" → regresa a STATUS |
| `BtnB` corto | Ítem siguiente (cicla) |
| `BtnB` mantenido | Auto-avance rápido (medido con `millis()`; M5Unified 0.2.x no genera eventos de repetición) |

No hay gestos de mantener en `BtnA` ni doble pulsación: el modelo es
**B = cambiar de ítem, A = ejecutar**, y "salir" es un ítem más del menú.

### Orden de los ítems del selector (agrupado por función, mapeo real Practical Series II)
Con los ids de `ir_codes.h` (1=On, 2=Ahorro, 3=Off, 4=Flash, 5=Timer24H, 6=Timer1H,
7=Suave, 8=Dim+, 9=Dim−, 10=R, 11=G, 12=B, 13–20 colores presets, 21=Blanco):

1. **Encendido:** On (1), Off (3), Ahorro (2)
2. **Modos:** Flash (4), Suave (7), Blanco (21)
3. **Brillo:** Dim+ (8), Dim− (9)
4. **Temporizadores:** Timer24H (5), Timer1H (6)
5. **Colores:** R (10), G (11), B (12), Rojo (13), Verde (14), Azul (15),
   Granate (16), Naranja (17), Cielo (18), Violeta (19), Lima (20)
6. **"‹ Volver a estado"** al final del ciclo (índice 21, id sentinela 0)

> Importante: NO reordenar `IR_BUTTONS` (la web depende de los ids 1..21 en su orden
> físico). El agrupamiento se hace con una tabla índice aparte.

### Pantalla del selector
- Mantener la cabecera (WiFi/batería) para no perder contexto.
- Panel central: nombre del ítem en grande, muestra de color (`colorHex`),
  grupo actual, índice (X/22) y pistas de gesto (`A=OK · B=Siguiente · B□=rápido`).
- El ítem "‹ Volver a estado" se dibuja distinto: sin muestra de color, en gris.
- La vista STATUS sigue mostrando el último botón enviado, así que lo mandado
  desde el selector queda reflejado al volver (mismo `IRManager`).

## 3. Cambios por archivo

### 3.0 Paso previo: `include/ir_codes.h` (mapeo real del mando) ✔
- Etiquetas y `colorHex` del mando real **"Practical Series II"** (antes venían del mapa genérico "Magic Lighting"); comandos NEC intactos.
- Añadida `SELECTOR_ITEMS` (orden agrupado del selector), `SELECTOR_ITEM_COUNT`, `SELECTOR_EXIT_INDEX` y `selectorGroupName()`.
- La web refleja los cambios sola (renderiza desde `/api/buttons`).

### 3.1 Nuevo: `include/local_control.h` + `src/local_control.cpp` ✔
Módulo pequeño que encapsula toda la lógica local (≈100 líneas):

```cpp
class LocalControl {
public:
    enum class View : uint8_t { STATUS, SELECTOR };

    void begin();                 // Configura el control local (auto-avance medido en update())
    void update(IRManager& ir);   // Llamar en cada loop(); lee botones y envía IR

    View view() const;
    size_t selectedIndex() const; // Índice dentro de SELECTOR_ITEMS
    const IRButton* selectedItem() const; // nullptr si es "‹ Volver"
    bool isExitItem() const;
    const char* viewName() const; // "ESTADO" / "SELECTOR" para Serial/UI
};
```

Detalles internos:
- `constexpr uint8_t SELECTOR_ITEMS[] = { 1,3,2, 4,7,21, 8,9, 5,6, 10,11,12,13,14,15,16,17,18,19,20, 0 };`
  (0 = "‹ Volver a estado"), `constexpr size_t SELECTOR_ITEM_COUNT` (22). La tabla
  y el grupo de cada índice (`selectorGroupName()`) viven en `include/ir_codes.h`,
  junto a los datos de los botones; NO se altera el orden ni los ids de `IR_BUTTONS`.
- Estado: `View _view`, `size_t _selIndex`, `bool _bulbOn` (para el toggle).
- Toggle en STATUS: `BtnA` corto → `sendButton(_bulbOn ? 3 : 1)` y actualizar `_bulbOn`.
- Entrar al selector: restaurar `_selIndex` del último ítem usado; si ese índice
  es el de "‹ Volver", arrancar en el índice 0.
- Al enviar On (id 1) u Off (id 3) desde el selector, actualizar `_bulbOn` también.
- Todo envío pasa por `irManager.sendButton(id)` (ya trae trama + 3 repeticiones).
- Auto-avance rápido del selector manteniendo `BtnB` medido con `millis()`
  (M5Unified 0.2.x **no** genera eventos de repetición: no existe `setRepeat`/
  `wasRepeat` en `Button_Class`): retención inicial 600 ms
  (`Config::SELECTOR_HOLD_ADVANCE_MS`), avance cada 300 ms
  (`Config::SELECTOR_ADVANCE_EVERY_MS`).
- Logs por Serial: `[BTN] ...` (entrada al selector, envío con id+nombre, vuelta a estado).

### 3.2 Modificar: `include/ui_display.h` + `src/ui_display.cpp` ✔
- Añadido `void renderSelector(size_t index, bool wifiReady, uint8_t clients, int32_t batteryPercent);`
  (cabecera compartida, grupo, posición X/22, muestra de color, pistas de gesto;
  el ítem "‹ Volver" en gris y sin muestra).
- `render()` de la vista de estado, intacto. Patrón `M5Canvas` reutilizado.

### 3.3 Modificar: `src/main.cpp` ✔
- `LocalControl localControl;` instanciado y `localControl.begin()` en `setup()`.
- En `loop()`, `localControl.update(irManager)` (repinta inmediatamente si cambia
  vista/índice o se envía) y el refresco de pantalla elige vista según `LocalControl`.
- Banner de arranque actualizado con los botones.

### 3.4 Sin cambios
- `include/ir_manager.h/.cpp`, `include/web_portal.h/.cpp`, `include/web_ui.h` y la
  librería `lib/IRNec`: la Fase 3 no los toca (el `NecReceiver` sigue usándose solo
  para `loopback`/`listen` por Serial). `include/ir_codes.h` cambió solo en el
  Paso previo (3.0), sin tocar ids ni comandos.

## 4. Documentación (al cerrar la fase)

1. `docs/HOJA_DE_RUTA.md` — reescribir la sección "Fase 3":
   - Nuevo objetivo: control local transmisión-only (BtnA/BtnB + selector).
   - Marcar los pasos según se completen.
   - Nota: inspector IR en pantalla queda **descartado/opcional** (Fase 4),
     el RX sigue disponible solo como diagnóstico por Serial (`loopback`/`listen`).
2. `02-mando-web-rgb/README.md` — añadir sección "Control local (Fase 3)":
   tabla de gestos, explicación del toggle ciego y captura/descripción del selector.

## 5. Orden de trabajo (checklist de implementación)

- [x] **Paso 3.0** — `ir_codes.h`: mapeo real Practical Series II + tabla del selector.
- [x] **Paso 3.1** — `local_control.h/.cpp`: tabla índice, máquina de estados, toggle, logs.
- [x] **Paso 3.2** — `ui_display`: `renderSelector()` con el layout descrito.
- [x] **Paso 3.3** — `main.cpp`: cablear `LocalControl` en `setup()`/`loop()` y el reparto de vistas.
- [x] **Paso 3.4** — Compilar (`pio run -d 02-mando-web-rgb`: SUCCESS, RAM 16,0 %, Flash 39,3 %).
- [x] **Paso 3.5** — Flashear y validar en hardware (ver §6). **Validado por el usuario:** toggle, selector, envíos, vuelta a estado y convivencia con la web.
- [x] **Paso 3.6** — Documentación (`HOJA_DE_RUTA.md` Fase 3 reescrita, `PLAN_DE_PROYECTO.md` §4 y README de `02-mando-web-rgb`).

## 6. Validación en hardware (criterios de aceptación)

Con la bombilla E27 real al alcance del LED IR (borde superior del StickS3):

1. Arranque normal: la vista de estado se ve igual que antes (sin regresiones).
2. Toggle: `BtnA` enciende → otra pulsación apaga; el "estado ciego" se nota
   al usar antes el mando físico o la web (primer toque puede no cambiar nada).
3. Entrada al selector con `BtnB`, arranque en el último ítem usado.
4. Ciclo completo con `BtnB` corto: pasa por los 22 ítems y vuelve a empezar.
5. Auto-avance rápido manteniendo `BtnB`: recorre la lista de forma continua.
6. Envío desde el selector: On, Off, Auto, Bright±, Effect±, Speed± y colores
   cambian la bombilla real igual que la web.
7. "‹ Volver a estado" regresa a la vista STATUS y el "último botón enviado"
   refleja lo mandado.
8. El mando web sigue funcionando en paralelo mientras se usa el control local.
9. Logs `[BTN]` coherentes por Monitor Serie.

## 7. Fuera de alcance (explícito)

- Inspector IR en pantalla / modo receptor (descartado; opcional en Fase 4).
- Auto-retorno a STATUS por inactividad (no solicitado; fácil de añadir después).
- Repetición continua manteniendo `BtnA` (los 3 repeats NEC bastan; el brillo
  se ajusta con pulsaciones sucesivas de Bright±).
- Persistencia NVS de ajustes (`duty`, `repeats`, `txpin`): Fase 4.
- Escenas y renombrado de teclas: Fase 4.
