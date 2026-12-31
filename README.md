# mat-plugins

Plugins VST3 de mat.mp3 para voz urbana melódica.

| Plugin | Qué hace | Estado |
| - | - | - |
| mat.zip | Doma las S y T sin apagar la voz | Primera versión |
| mat.mp3 | Vocal strip | Pendiente |
| mat.exe | Glitch cyberpunk | Pendiente |
| mat.mp4 | Ad-libs y espacio | Pendiente |

## Instalar mat.zip en Windows

1. En la pestaña **Actions**, abre la última ejecución con check verde.
2. En **Artifacts**, descarga `mat-zip-windows-x64` (necesitas tener la sesión iniciada en GitHub).
3. Descomprime y copia `mat.zip.vst3` completo a `C:\Program Files\Common Files\VST3`.
4. En FL Studio: **Options > Manage plugins > Find installed plugins**.

`mat.zip.vst3` es una carpeta, no un archivo: cópiala entera, sin abrirla ni cambiarle el nombre.

## Usar mat.zip

Ponlo justo después de Fresh Air, en lugar del de-esser de Maximus. No agrega latencia.

| Control | Qué hace | Inicio |
| - | - | - |
| Tame | Cuánto baja las S y T | 50 % |
| Focus | Centro de la zona filosa, 3 a 9 kHz | 6.5 kHz |
| Air Keep | Cuánto aire protege por encima del foco | 70 % |
| Mix | Mezcla con la voz original | 100 % |
| Listen | Deja oír solo lo que se está quitando | Apagado |

Para ajustarlo, activa Listen y mueve Focus hasta oír sobre todo eses. Si se escucha la palabra completa, baja Tame. Apaga Listen al terminar.

## Código

- `shared/`: procesamiento de audio reutilizable entre plugins.
- `plugins/`: un directorio por plugin.
- `.github/workflows/build.yml`: compila, prueba y valida en cada cambio.

Usa [JUCE](https://juce.com), que se ofrece bajo AGPLv3 o licencia comercial. Revisa esos términos antes de vender o distribuir los plugins.
