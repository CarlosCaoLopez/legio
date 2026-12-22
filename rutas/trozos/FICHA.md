# Ruta `trozos`

Interpretar a la vez los trozos de un contenido grande (más de 8 MB).

- **Condición:** Desde el principio hasta donde se reparte solo hay órdenes que no necesitan MuPDF ni cambian el recorte (nada de `W`, `gs`, `Do`, `sh`, patrones ni CMYK), y no hay `/DefaultRGB` ni `/DefaultGray`. Ningún trozo cierra más `q` de los abiertos. Cada trozo acaba sin path, texto ni recorte a medias, que es lo que supuso el siguiente.
- **Lo que cuesta comprobarla:** Una pasada en paralelo por las órdenes, sin mirar los números: 23 ms para 25,9 millones.
- **Teorema:** `Trozos.resume_ok` y `Trozos.nivel_ok`: ejecutar solo lo que sobrevive de cada trozo (las matrices, en su orden, y lo último de cada hueco) da el mismo estado que ejecutarlo entero. No supone que multiplicar matrices sea asociativo, porque con `double` no lo es.
- **Emitido y a mano:** Nada emitido. A mano: `por_trozos` en `motor/escena.c`. Que cada orden caiga en el hueco que le toca está probado, no demostrado.
- **Si falla:** Desde el primer trozo que no se puede repartir, en serie con el estado exacto. Si un trozo no acaba donde se suponía, o hay menos de 4, todo en serie. Una fuente o un glifo que falta repite ese trozo en el hilo principal.
- **PDFs que la rompen** (`python3 pruebas/rotos.py trozos`; con la ruta y sin ella, los mismos bytes): hondo, path-entre-trozos, letra-nueva, Q-de-mas, recorte-en-medio, gs-en-medio, texto-sin-cerrar, orden-desconocida, matrices-seguidas, fuente-que-falta, muchos-q. Además, 60 contenidos al azar con 2 a 16 hilos: 0 distintos.
- **Tiempos:** abismo, 2268 → 1318 ms de mediana (21 tomas alternadas, Ryzen 7 4800HS). Los paths de muchos tramos que solo se trazan se parten por subcaminos (`faena_larga`), y cada parte se hace por lotes de 4.096 órdenes. Los rectángulos sin guiones, con la matriz sin giro, van de la orden a sus cajas (`rectangulos`); si el subcamino no lo es, sigue el camino normal. Lo prueban los casos de trazo de `pruebas/corrido.py`, que fallan si no se parte.
- **Probado y quitado:** guardar lo leído en bloques grandes por hilo (leer pasó de 165 a 225 ms; con la ruta `corrido` sí gana, `medidas/corrido.md`) y un búfer de texto fijo por hilo (3 ms más en todos los PDFs).
