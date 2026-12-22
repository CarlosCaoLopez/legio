# Licencias de los componentes

**Legio es AGPL-3.0-only.** Se enlaza con MuPDF, que es AGPL-3.0, y el conjunto tiene que distribuirse con esa licencia.

| Componente | Licencia | Cómo se usa |
|---|---|---|
| MuPDF 1.28.7 (Artifex) | AGPL-3.0 | Se baja al compilar, se parchea y se enlaza. No está en el repositorio |
| Bibliotecas de MuPDF (FreeType, HarfBuzz, OpenJPEG, libjpeg, lcms2, jbig2dec, zlib, brotli…) | Las suyas, en su `thirdparty/` | Dentro de MuPDF |
| Lean 4 | Apache-2.0 | Solo para demostrar y generar `gen/`; no se distribuye |
| pdf-arena | MIT | Las pruebas usan una copia; no hay código suyo aquí |

Por eso `LICENSES/` solo tiene la AGPL. Si empaquetas el binario, añade las licencias de las bibliotecas de MuPDF.

**Qué te exige:** si distribuyes Legio o una versión modificada, o la ofreces por red, tienes que dar su código con la misma licencia. No hay cláusulas añadidas ni garantía. Artifex vende
licencias comerciales de MuPDF; no cubren el código de Legio.
