# Publicar una versión en astrok.eu

Todo lo que se publica sale de la carpeta `bin/` de este repositorio. La web (repositorio
*AstroK Web*) solo lo copia, igual que hace con el rotador/enfocador en `/ascom/`. El panel va en
su propia carpeta, **`/flat/`**: la app lee el catálogo de `https://astrok.eu/flat/fw.php`
(`ascom-driver/Firmware.cs`, `Catalogo.Url`).

## 1. Generar

1. Subir la versión del firmware en `platformio.ini` (`custom_version`) y, si cambia la app, la
   de `ascom-driver/AssemblyInfo.cs` (y `DriverVersion` en `CoverCalibrator.cs`, con dos cifras).
2. `.\scripts\build_fw.ps1` deja `bin/astrokpanel_EL_v<x.y.z>_<aaaammdd>.bin` y borra los
   anteriores.
3. `.\ascom-driver\build.ps1` deja `bin/AstroKPanel-Setup-<x.y.z>.exe` y borra el anterior.
4. Si cambia el driver INDI (versión en `project(...)` de `indi-driver/CMakeLists.txt`):
   `.\scripts\build_indi.ps1 -Equipo sergio@<ip-de-la-raspberry>` lo compila en la Raspberry con
   PINS y deja `bin/indi-astrok-panel_<x.y.z>_arm64.deb`, borrando el anterior.

**Los nombres son parte del contrato**: la app saca de ellos variante y versión y rechaza un
fichero renombrado. Se publican tal cual.

## 2. Copiar a la web

| `bin/` de este repositorio | Destino en *AstroK Web* |
| --- | --- |
| `fw.php` | `src/flat/fw.php` |
| `astrokpanel_*.bin` | `src/flat/` + ficha `src/content/downloads/fw-astrok-panel-el-<x.y.z>.md` (`section: firmware`, `file: /flat/<nombre>`) |
| `AstroKPanel-Setup-*.exe` | `src/flat/` + ficha `src/content/downloads/drv-astrok-panel-<x.y.z>.md` (`section: desktop`, `file: /flat/<nombre>`) |
| `indi-astrok-panel_*.deb` | `src/flat/` + ficha `src/content/downloads/drv-astrok-panel-indi-<x.y.z>.md` (`section: linux`, `file: /flat/<nombre>`) |

`src/flat/` es una copia exacta de `bin/` (menos `.gitkeep`): lo que sobra allí se borra, porque
`fw.php` ofrece a la app todo lo que haya en la carpeta.

**Solo la primera vez**: añadir en `eleventy.config.js` de la web
`eleventyConfig.addPassthroughCopy("src/flat");`, junto al de `src/ascom`, y actualizar la ficha
`src/content/products/flat-panel.md` (hoy describe el panel con Arduino Nano) con el repositorio
de este proyecto, la tapa, el panel EL y el driver.

Las notas de cada ficha salen de `ascom-driver/README-Panel_es/_en.txt` y de las descripciones
por variante de `bin/fw.php`.

## 3. Comprobar

- `https://astrok.eu/flat/fw.php` devuelve los `.bin` y el `.exe` con su `sha256`.
- En la aplicación, pestaña **Firmware**, "Buscar actualizaciones" los lista, y una app más
  vieja avisa de la nueva en el pie de la ventana.
