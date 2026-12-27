# Drowzy Anti-Harsh 0.1.0

Reductor espectral dinámico de estridencia, por **Drowzy The Producer**. Plugin VST3 para Windows de 64 bits.

![Interfaz](docs/captura-interfaz.png)

*Captura generada por las pruebas en Linux con datos reales del motor.*

Es una primera versión: el motor pasa las pruebas numéricas, pero **nadie la ha escuchado todavía** ni la ha abierto en un DAW. La versión de Windows se compila por primera vez en GitHub Actions.

## Obtener el plugin

1. Crea un repositorio nuevo en GitHub.
2. Descomprime el .zip y sube su contenido. `CMakeLists.txt` y la carpeta `.github` deben quedar en la raíz. Con GitHub Desktop o con Git no se pierde ninguna carpeta:

   ```
   git init
   git add .
   git commit -m "Drowzy Anti-Harsh 0.1.0"
   git branch -M main
   git remote add origin https://github.com/TU-USUARIO/TU-REPOSITORIO.git
   git push -u origin main
   ```

3. Abre la pestaña **Actions** y entra en la ejecución "Compilar Drowzy Anti-Harsh".
4. Al terminar, descarga **Drowzy-Anti-Harsh-Windows-x64** al final de la página.
5. Copia la carpeta `Drowzy Anti-Harsh.vst3` a `C:\Program Files\Common Files\VST3\` y vuelve a escanear plugins en tu DAW.

Marca verde: compiló y pasó las pruebas. Marca roja con descarga disponible: compiló, pero falló alguna prueba. Si algo falla, envía el registro del paso en rojo.

## Uso

| Control | Función |
| --- | --- |
| Enfoque | Sensibilidad de la detección |
| Suavizado de bordes | Ancho de las transiciones, de 1/24 a 1/2 octava |
| Frecuencias | Límites de actuación. Arrastra los extremos, el centro o usa una zona |
| Intensidad | Cantidad y techo de atenuación (máximo 18 dB) |
| Oversampling | 1x, 2x, 4x, 8x, 16x o 32x. No automatizable |
| Escuchar Δ | Oyes solo lo que se está quitando. Se apaga al cerrar la ventana |

Perillas: arrastre vertical, **Shift** para ajuste fino, doble clic para volver al 50 %, clic en el número para escribirlo.

Analizador:

| Gesto | Efecto |
| --- | --- |
| Doble clic | Crear banda |
| Arrastrar centro o extremo | Mover o cambiar anchura |
| Rueda | Cambiar anchura de la banda elegida |
| Arrastrar una zona roja | La convierte en banda manual |
| Alt + clic | Activar o desactivar |
| Clic derecho sobre banda | Eliminar |
| Clic derecho sobre zona roja | Crear exclusión |
| Deshacer o Ctrl+Z | Revertir cambios en bandas |

## Estructura

```
Source/dsp/        motor sin JUCE: detector, STFT, sobremuestreo
Source/ui/         analizador, control de frecuencias, estilo
Source/Plugin*     procesador, estado, parámetros y ventana
Tests/             pruebas del motor y del plugin
docs/RESULTADOS.md mediciones, limitaciones y cambios
```

## Compilar en tu equipo

Requiere Visual Studio 2022 con C++ y CMake 3.22 o superior.

```
cmake -S . -B build -A x64
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

## Parámetros

| Identificador | Rango | Inicial |
| --- | --- | --- |
| `focus` | 0–100 % | 50 % |
| `smooth` | 0–100 % | 50 % |
| `intensity` | 0–100 % | 50 % |
| `fmin` | 20 Hz–20 kHz | 1 kHz |
| `fmax` | 20 Hz–20 kHz | 12 kHz |
| `oversampling` | 1x–32x | 1x |

Las bandas y las exclusiones (hasta 32 de cada tipo) se guardan con el proyecto. No se automatizan.
