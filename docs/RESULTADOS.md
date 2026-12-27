# Resultados, limitaciones y cambios

Medido en un contenedor Linux de un núcleo. Las cifras de tu PC serán distintas.

## Pruebas superadas

| Prueba | Resultado |
| --- | --- |
| Intensidad 0 % a 1x | Diferencia de pico −138 dBFS respecto a la entrada retrasada |
| Paso sin reducción de 2x a 32x | Error de pico entre −88 y −114 dBFS |
| Ruido rosa, Enfoque e Intensidad 50 % | Reducción media 0.0 dB en 1–12 kHz |
| Resonancia de +12 dB (2.5, 4 y 8 kHz), Intensidad 70 % | Centro a menos de 0.06 semitonos; 3.4–4.0 dB de reducción media |
| Fuera del rango y en exclusiones | 0 dB |
| Banda manual sobre resonancia suave | 1.7 dB extra (0.7 dB con Enfoque 100 %) |
| Bloques de 1, 64 y 4096 muestras | Salida idéntica |
| 44.1 a 192 kHz con NaN e infinito en la entrada | Salida finita |
| Estado, deshacer, mono, bypass, gestos de ratón | Correctos |
| pluginval 1.0.4, nivel 8 (VST3 de Linux) | SUCCESS |
| AddressSanitizer y UBSan sobre el motor | Sin errores |

## Latencia y CPU (48 kHz, estéreo, bloque de 64; plazo 1.33 ms)

| Factor | Latencia (muestras) | CPU media | Peor bloque |
| --- | --- | --- | --- |
| 1x | 2048 (42.7 ms) | 1.0 % | 0.11 ms |
| 2x | 2117 | 1.7 % | 0.13 ms |
| 4x | 2124 | 2.4 % | 0.17 ms |
| 8x | 2126 | 3.5 % | 0.34 ms |
| 16x | 2127 | 6.0 % | 0.50 ms |
| 32x | 2128 (44.3 ms) | 11.7 % | 1.45 ms |

El peor bloque cambia entre ejecuciones. A 32x se midieron de 0.95 a 1.9 ms, así que con buffers pequeños puede haber cortes.

## Sin probar

- Escucha: transparencia, voces, leads, guitarras y mezclas.
- Pre-eco y pérdida de pegada en transitorios.
- Cualquier DAW y la compilación de Windows.
- Validador oficial de Steinberg.

## Comportamiento que debes conocer

- **Un tono puro se atenúa** (3 kHz: −4.2 dB al 50 % de Intensidad, −8.2 dB al 100 %). Para el detector es un pico máximo.
- El detector no distingue siempre un armónico brillante de uno molesto.
- En graves la resolución es limitada (bins de 23 Hz a 48 kHz).
- Al cambiar el Oversampling hay un silencio breve y un fundido de entrada.

## Diferencias respecto al informe de Fase 1

| Informe | Implementado | Motivo |
| --- | --- | --- |
| Comparar STFT con motor híbrido (D1) | Solo STFT | Pendiente: decidir tras escuchar transitorios y latencia |
| Relleno con ceros en la STFT | No incluido | Simplicidad; el suavizado mínimo limita el solapamiento circular, sin medición específica |
| Repartir las FFT grandes entre bloques | No incluido | Pendiente |
| Umbral de 12 a 3 dB | De 10 a 2 dB, con pendiente 1.6 × Intensidad | La curva inicial apenas reducía (1.5–2 dB en la prueba de resonancia) |
| Banda manual 6 dB más sensible | 6 dB con Enfoque bajo, menos al subirlo | El umbral nunca baja de cero |
| Análisis de la serie armónica | Implícito en la envolvente de picos | Sin análisis armónico propio |
| Zoom del analizador | No incluido | Las bandas solapadas se eligen con clics sucesivos |

## Recursos gráficos

El personaje es un recorte de tu imagen de referencia (324 × 236 px), y se verá algo borroso en pantallas de alta densidad. Sustituye `Assets/mascot.png` por un render con el mismo encuadre y el triple de resolución. La rotulación de "DROWZY" y "DROWZY THE PRODUCER" está dibujada en el código.
