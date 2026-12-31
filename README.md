# mat-plugins

Plugins VST3 de mat.mp3 para voz urbana melódica.

| Plugin | Qué hace | Rama |
| - | - | - |
| mat.fet | Compresor FET con color, antes del EQ | `mat-fet` |
| mat.eq | Ecualizador de cinco pasos con curva de voz brillante | `mat-eq` |
| mat.one | Compresor de una perilla con puerta de ruido | `mat-one` |
| mat.res | Doma resonancias que aparecen y desaparecen | `mat-res` |
| mat.six | Seis efectos de voz en un panel | `mat-six` |
| mat.rack | Cadena de voz completa con macros | `mat-rack` |
| mat.vox | Nivelador en serie, curva sonrisa y drive | `mat-vox` |
| mat.zip | Doma las S y T sin apagar la voz | `mat-zip` |
| mat.mp3 | Vocal strip para AT2020 | `mat-mp3` |
| mat.space | Envío con reverb, delay corto y chorus | `mat-space` |
| mat.echo | Delay a tempo con carácter análogo | `mat-echo` |
| mat.dup | Doblaje automático estilo cinta | `mat-dup` |
| mat.mp4 | Ad-libs: delay a tempo, reverb oscura, paneo | `mat-mp4` |
| mat.exe | Glitch, voz robótica, bitcrusher y radio | `mat-exe` |
| mat.chop | Volumen rítmico para vocal chops | `mat-chop` |

## Instalar en Windows

1. En la pestaña **Actions**, abre la última ejecución con check verde de la rama del plugin.
2. En **Artifacts**, descarga el zip (necesitas la sesión iniciada en GitHub).
3. Descomprime y copia las carpetas `.vst3` completas a `C:\Program Files\Common Files\VST3`, sin cambiarles el nombre.
4. En FL Studio: **Options > Manage plugins > Find installed plugins**.

## Código

- `shared/Core.h` y `shared/Dsp.h`: base común y piezas de audio.
- `shared/MatPlugin.cpp`: envoltorio JUCE, igual para todos.
- `plugins/mat-x/`: el sonido de cada plugin (`XCore.h`), sus pruebas (`Checks.h`) y su maqueta.
- `maqueta/build.sh`: genera la maqueta HTML con el mismo código de audio, compilado a WebAssembly.

Usa [JUCE](https://juce.com), que se ofrece bajo AGPLv3 o licencia comercial. Revisa esos términos antes de vender o distribuir los plugins.
