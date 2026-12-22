# Semillas reservadas (fase 7)

900001 a 900005, sin mirar hasta el 22-12-2026.

- **La primera encontró un fallo de verdad.** Su gigapixel pesa 2,25 GB y el motor caía con una violación de segmento: `seek_buffer` de
  MuPDF 1.28.7 (`source/fitz/stream-open.c`) guarda el salto en un `int`, y el fichero se abría como memoria. Afecta a cualquier PDF de más
  de 2 GiB abierto así. Arreglado en `motor/pagina.c` con un salto propio de 64 bits; la prueba es `pruebas/enorme.py` (antes, 6 de 6 mal;
  ahora, 6 de 6 iguales). MuPDF no se ha tocado ni se ha avisado a nadie.
- **Metamórfica, 5 semillas: 1 pasa del límite.** Fractal reducido de la 900003: con y sin rutas se separan 1,681 niveles (límite, 1,6; en las
  semillas 1 a 20 el máximo fue 1,539). Frente a la respuesta calculada para ese tamaño, con rutas queda a 0,990 y sin ellas a 2,276: la ruta es la
  que acierta más, igual que en las semillas 900001 y 1 a 5 (0,83-1,01 frente a 1,65-1,99). El límite no se ha cambiado.
