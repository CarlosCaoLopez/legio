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
