# Semillas reservadas (fase 7)

900001 a 900005, sin mirar hasta el 22-12-2026.

- **La primera encontró un fallo de verdad.** Su gigapixel pesa 2,25 GB y el motor caía con una violación de segmento: `seek_buffer` de
  MuPDF 1.28.7 (`source/fitz/stream-open.c`) guarda el salto en un `int`, y el fichero se abría como memoria. Afecta a cualquier PDF de más
  de 2 GiB abierto así. Arreglado en `motor/pagina.c` con un salto propio de 64 bits; la prueba es `pruebas/enorme.py` (antes, 6 de 6 mal;
  ahora, 6 de 6 iguales). MuPDF no se ha tocado ni se ha avisado a nadie.
- **Metamórfica, 5 semillas: 1 pasa del límite.** Fractal reducido de la 900003: con y sin rutas se separan 1,681 niveles (límite, 1,6; en las
  semillas 1 a 20 el máximo fue 1,539). Frente a la respuesta calculada para ese tamaño, con rutas queda a 0,990 y sin ellas a 2,276: la ruta es la
  que acierta más, igual que en las semillas 900001 y 1 a 5 (0,83-1,01 frente a 1,65-1,99). El límite no se ha cambiado.
- **Fidelidad, 5 semillas a tamaño completo** (`reservadas.txt`): 0,9541 · 0,9550 · 0,9608 · 0,9521 · 0,9556. Con la de trabajo, 0,9581. Lo peor es
  siempre el ovillo, entre 4,9 y 6,8: con la semilla de trabajo parecía «unos 5» y era optimista. Ningún testigo falla (los casos que no lo tienen salen con «-»).

## Mutaciones, hilos y estabilidad

- **20000 mutaciones con ASan y UBSan (semilla 77): 12 caídas, todas la misma.** Un número con más de 19 decimales, `0.000…01`, salía de la tabla de potencias
  de `motor/orden.c`; sin ASan no caía, dividía por basura. Estaba en el lector desde el principio. Arreglado; la prueba es `pruebas/numeros.py` (antes, 5 de 12
  mal; ahora, 0) y los 12 ficheros ya no avisan. Sin coste: 15 tomas alternadas, entre 0,99 y 1,02.
- TSan: 104 PDFs, 0 mal. Estabilidad con ASan: 26 casos y 150 de 150 mutaciones de la arena.
- Aviso conocido, ajeno: libjpeg (`jdmarker.c:506`, dentro de MuPDF) calcula la dirección de una tabla antes de comprobar el índice, y luego lo rechaza con un
  error. No lee nada fuera. No se ha tocado.
- **El plan pide un millón de mutaciones y se han hecho unas decenas de miles**: 20000 tardan 51 minutos aquí, un millón serían unas 43 horas.
- **Repetido con el arreglo (`3e9555b`), semilla 78: 20000 mutaciones, 0 caídas, 0 cuelgues.** TSan, 104 PDFs, 0 mal; estabilidad con ASan, 27 de 27.
