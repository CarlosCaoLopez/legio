# Ruta `imagen`

Imágenes Flate de 8 bits que se reducen, sin guardar nunca lo descomprimido.

- **Condición:** RGB o gris de dispositivo, 8 bits, sin predictor, máscara ni `/Decode` distinto del normal; ejes sin girar; se reduce en los dos; el flujo se infla entero.
- **Lo que cuesta comprobarla:** Mirar el diccionario.
- **Teorema:** `Flate.trozos_ok`, `marcadores_ok` y `ventana_ok`: inflar por trozos con marcas y coserlos da lo mismo que en serie. `Caja.suma_ok` (60.000 bytes caben en `uint32_t` y, exactos, en `float`), `reparto_ok` y `reparto_nadie` (los dos pesos de un píxel son lo que pisa de cada columna, y ninguna otra lo ve) y `trozos_ok` (da igual el orden y el hilo).
- **Emitido y a mano:** Emitido: `gen/cose.h`. A mano: el filtro de caja, que suma en `float` por hilo: el último bit depende del reparto y entre dos ejecuciones algún píxel puede cambiar en 1 nivel. `Caja.lean` habla de enteros: esto no lo cubre.
- **Si falla:** La página entera va a MuPDF.
- **PDFs que la rompen** (`python3 pruebas/rotos.py imagen`): predictor, decode-al-reves, girada, ampliada, mascara-suave, cuatro-bits, corta; y que no la rompen: bloques-sin-comprimir, tabla-fija, solo-huffman, comienzos-falsos, volteada.
- **Tiempos:** en `medidas/resultado.md`. Medidos en un Ryzen 7 4800HS con Linux; el objetivo del plan es para un M1 Pro y **no se ha podido comprobar**.
