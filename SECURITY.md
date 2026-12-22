# Seguridad

Un lector de PDF abre ficheros de desconocidos, así que un fallo de memoria aquí importa.

## Avisar de un fallo

**No abras una incidencia pública.** Usa el [aviso privado de GitHub](https://github.com/CarlosCaoLopez/legio/security/advisories/new). Ayuda mucho el PDF que lo provoca, la
orden exacta y, si puedes, la salida de `legio-asan` (`ASAN=1 terceros/mupdf.sh .trabajo && make asan`).

Objetivo: acusar recibo en 72 horas y contarte cómo va en 14 días. El fallo se hace público cuando haya arreglo, de acuerdo contigo y con tu nombre si quieres.

## Versiones

Solo se arregla la última publicada.

## Límites conocidos

- No se aísla del sistema: para PDFs hostiles, ejecútalo con permisos y memoria limitados.
- Lleva MuPDF 1.28.7 dentro, con cinco parches. Los fallos de MuPDF también nos afectan.
- Las mutaciones con ASan y UBSan no encuentran caídas hoy; eso no demuestra que no las haya. Lo hecho está en `medidas/reservadas.md`.

Es software libre, gratuito y sin fines comerciales, sin garantía. Creemos que queda fuera de las obligaciones de fabricante del Reglamento europeo de Ciberresiliencia, pero
seguimos sus buenas prácticas.
