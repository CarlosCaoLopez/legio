# Un corpus que no es de la arena

Los 1.133 PDFs de prueba de pdf.js (commit fee7cd0), 2 páginas de cada uno a 600 px, contra MuPDF (el nuestro, sin rutas):

    python3 -I banco/corpus.py .trabajo/corpus

- 0 caídas. Páginas dibujadas por el motor propio, 547; por la reserva, 1.007.
- Diferencia media por fichero 0,408; mediana 0,000; p95 1,600. 29 ficheros pasan de 3 niveles.
- En esos 29 decide un árbitro: MuPDF a 4 veces el tamaño, reducido. **En 25 se acerca más el motor que MuPDF** (`tracemonkey`: 1,33 frente a 3,50).
- Los otros cuatro:
  - `perf_paths_hairlines`: grosor 0. La norma (8.4.3.2) dice un píxel del dispositivo; MuPDF lo hace más fino.
  - `pattern_fill_pending_state`: `re W f` con patrón y luego otro relleno. MuPDF pierde el recorte; el motor, no.
  - `perf_text_transformed` (5,37 frente a 3,94) y `perf_paths_curves` (3,51 frente a 2,96): miles de piezas encimadas. A la vista son iguales, pero
    aquí el motor queda algo más lejos y **no se ha buscado la causa exacta**.
- `tiling-pattern-tiny-steps-large` pide 1,4 billones de celdas: acaba en «se acaba el plazo», también en MuPDF.
- Con ASan y UBSan, 1 aviso: una fuga de 24 bytes dentro de MuPDF en `paragraph_and_link`, que también sale con la reserva sola.

Lo que se arregló gracias a esto: la reserva repartía entre bandas páginas con imágenes grandes y cada banda descomprimía la imagen entera
(`issue19517`: 159 → 11 s), y había bucles de MuPDF que no atendían al plazo.

## Las imágenes de la reserva

La reserva repartía por bandas las páginas con imágenes, y con 16 hilos el dibujo podía cambiar de una pasada a otra (hasta 118 niveles en un píxel).
Ahora no se parten, ni tampoco las que tienen degradados, grupos, máscaras o patrones; solo las muy cargadas
(más de 200.000 puntos), siempre en 16 bandas. Se pierde el reparto en las demás: no se ha medido cuánto cuesta. Con el primer cambio, al compararlo con la versión anterior a 600 px (`banco/compara.py`), 161 PDFs se separan más de 1 nivel, y
**los 161 son idénticos, byte a byte, a la versión anterior con un solo hilo**, que no repartía.

## El dibujo no depende de los hilos

`./lema` con 16 hilos contra `MOTOR_HILOS=1`, a 600 px, sobre 1.492 PDFs (corpus, arena, versiones pequeñas y rotos): **1.491 idénticos**. El que falta es
gigapixel, 22 bytes de ±1: suma en `float` y el orden cambia (está en la ficha de `imagen`).

La primera pasada daba 118 distintos de 1.232 y sacó dos fallos del motor, que ya estaban en `d5a02ec`: puntos partidos por un corte de la lectura, y
piezas del mismo color que no se sumaban a los dos lados de un corte (`issue12810`, hasta 71 niveles).

## Páginas sueltas o seguidas

Las cuatro primeras páginas de los 1.133 PDFs, en un proceso y una a una: 1.303 páginas, 1 distinta (`pr4922.pdf`, página 2, un «3» de otra fuente). Es de MuPDF: su
lector tal cual da las mismas 273 diferencias. Va a la reserva por una fuente Type3 y lo que cambia es lo que ya hay en su caché de glifos.
