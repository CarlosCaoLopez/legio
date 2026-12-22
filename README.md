# Lema

Motor de PDF en C para [pdf-arena](https://github.com/devruso-php-caca/pdf-arena). Dibuja con un motor propio, usa rutas rápidas cuando comprueba que
se cumple su condición y, para lo que no entiende, tiene MuPDF de reserva. Parte de esas condiciones están demostradas en Lean 4.

    ./genera.sh                       # comprueba los teoremas y que gen/ es lo que emiten (pide elan)
    terceros/mupdf.sh .trabajo        # baja MuPDF 1.28.7, comprueba su suma y lo compila
    make                              # deja ./lema
    ./lema fichero.pdf 1000 salida 1  # página 1, lado largo de 1000 px, en salida_p1.ppm
    ./prueba.sh                       # todo lo que no mide tiempo

- `motor/`: lector, lista de dibujo, pintado por bandas, funciones, capas y reserva. `rutas/`: las rutas, cada una con su `FICHA.md`.
- `lean/`: los teoremas y el emisor. `gen/`: C escrito por Lean; no se toca a mano.
- `banco/`: la arena sobre una copia, fidelidad, pruebas metamórficas, mutaciones, corpus ajeno y tiempos. `pruebas/`: las de la fase 0 y los PDFs que
  rompen cada condición. `medidas/`: lo medido, también lo que no sirvió.

`MOTOR_CRONICA=1` cuenta qué ruta salta y por qué; `MOTOR_SIN=puntos,rondas,...` las apaga; `MOTOR_RESERVA=1` lo dibuja todo MuPDF; `MOTOR_PLAZO`,
segundos antes de rendirse; `MOTOR_HILOS`, cuántos.

**Lo que no está comprobado:** todo se ha medido en un portátil x86 con Linux. Compila para un Mac M1 con el clang de Zig, pero no se ha ejecutado ni medido en ninguno. Lean demuestra que el
plan equivale al modelo; que el modelo sea PDF lo dicen las pruebas.

Licencia: AGPL-3.0, por MuPDF. Ver `LICENSE` y `NOTICE`.
