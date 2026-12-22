# Ruta `rondas`

Funciones PostScript con rachas de (x, y) → (y, x + y² + k) o (y, x + c·y + k) módulo p.

- **Condición:** La función, ejecutada con símbolos, solo deja esos polinomios; coeficientes enteros ≥ 0; `/Domain` dentro de [0, 46340]; p impar, 3 ≤ p ≤ 5787, el mismo en toda la racha; ningún paso intermedio se sale de 31 bits; las igualdades de `Rondas.Enlace` en cada paso; 64 rondas o más.
- **Lo que cuesta comprobarla:** Una pasada simbólica por la función, una vez por página.
- **Teorema:** `Rondas.normal_ok`, `mas_ok`, `cabe_en_float32`, `reduce_ok`, y `Emisor.enlace_ok`: lo que comprueba el C implica `Enlace`.
- **Emitido y a mano:** Emitido: `gen/enlace.h` (las igualdades). A mano: el reconocedor, el producto de matrices y el bucle vectorial.
- **Si falla:** La función va por el evaluador general.
- **PDFs que la rompen** (`python3 pruebas/rotos.py rondas`): cubo, modulo, fraccion, signo, p-5791, pocas.
- **Tiempos:** en `medidas/resultado.md`. Medidos en un Ryzen 7 4800HS con Linux; el objetivo del plan es para un M1 Pro y **no se ha podido comprobar**.
