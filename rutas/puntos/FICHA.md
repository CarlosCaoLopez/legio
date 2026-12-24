# Ruta `puntos`

Rachas de trazos de longitud cero con remate redondo.

- **Condición:** Remate redondo, sin guiones, matriz que conserva los círculos, mismo grosor, color, matriz y recorte en la racha; opaco, modo Normal, sin máscara ni patrón. Radio de más de 8 px: los mismos discos, como polígonos.
- **Lo que cuesta comprobarla:** Una comparación de estado por racha, no por punto.
- **Teorema:** `Orden.mismo_color` y `Orden.union_sin_orden`: con un solo color, el orden entre hilos no cambia el resultado. Entre colores, `Orden.pinta_eq`.
- **Emitido y a mano:** Nada emitido. A mano: `rutas/puntos/puntos.c`. La tabla de sellos (64 muestras por píxel, 16 o 32 posiciones por eje) es una aproximación: está probada, no demostrada.
- **Cortes de la lectura:** un punto partido entre dos tramos entra en su racha (`punto_suelto`). Antes la rompía, y lo macizo dejaba ver el fondo según los hilos: helipuerto, 0,416 → 0,009. Prueba: `pruebas/paginas.py`, «largo: puntos».
- **Muchas rachas cortas:** se guardan las tablas de los últimos 32 radios, y la de un radio no se hace hasta que lleva q² puntos: antes, cada sello se calcula suelto, con las mismas cuentas. Si las coberturas pasan de 4 GB (rachas de puntos muy lejanos entre sí), va a la reserva.
- **Si falla:** Cada punto se dibuja como un círculo suelto, en su orden.
- **PDFs que la rompen** (`python3 pruebas/rotos.py puntos`): uno-translucido, todos-translucidos, multiplica, otro-grosor, orden-de-colores, remate-cuadrado, sin-remate, escala-desigual, q-en-medio, no-son-puntos, dos-grosores, cien-grosores, cada-uno-el-suyo, lejanos.
- **Tiempos:** en `medidas/resultado.md`. Medidos en un Ryzen 7 4800HS con Linux; el objetivo del plan es para un M1 Pro y **no se ha podido comprobar**.
