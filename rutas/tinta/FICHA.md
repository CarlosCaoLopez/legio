# Ruta `tinta`

Un trazo fino de decenas de miles de subcaminos, con cualquier matriz.

- **Condición:** El trazo es fino (0,75 px o menos), tiene 32.768 subcaminos o más, el lienzo no pasa de 64 píxeles por subcamino ni de 2²² en total, y no es una celda de patrón. Coordenadas por debajo de 10³⁸ y 2³⁰ piezas como mucho.
- **Lo que cuesta comprobarla:** Contar subcaminos, que al repartir ya estaban contados.
- **Teorema:** `Tinta.lean`. `reparto_ok`: repartir las piezas entre hilos de cualquier manera deja la misma rejilla, bit a bit. `cabe_ok`: con 2³⁰ piezas o menos, el total de un píxel cabe en 63 bits aunque las sumas intermedias den la vuelta. **No está demostrado** el redondeo de cada pieza a 2⁻³², ni que sumar áreas sea lo mismo que unirlas: no lo es si los trazos se pisan, y el camino normal hace lo mismo.
- **Emitido y a mano:** A mano. Cada hilo suma el área de sus piezas en una rejilla de enteros de 64 bits, sin guardar lados. Los rectángulos y polígonos cerrados se leen sin pasar por el intérprete, también girados.
- **Si falla:** Camino normal: cajas y lados en una lista, y por bandas. Con coordenadas sin sentido, MuPDF.
- **En qué cambia el dibujo:** En nada más que el redondeo (1 nivel), salvo un trazo recto y opaco que mezcle rectángulos con otras formas: el camino normal pinta las dos listas por separado y aquí se suman juntas.
- **PDFs que la rompen** (`python3 pruebas/rotos.py tinta`): grosor-cero, gruesos, pocos, lejisimos. Y con cuenta aparte: control, muy-fino, casi-un-pixel. El reparto, en `pruebas/corrido.py`.
- **Tiempos:** en `medidas/tinta.md`. Medidos en un Ryzen 7 4800HS con Linux; en un M1, sin medir.
