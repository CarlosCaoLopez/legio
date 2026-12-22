# Ruta `agujas`

Un relleno no nulo con cientos de miles de aristas largas.

- **Condición:** Más de 200.000 aristas, regla no nula y altura media de 8 filas o más.
- **Lo que cuesta comprobarla:** Una suma por muestreo de las alturas.
- **Teorema:** Ninguno propio. Contar vueltas en complemento a dos es exacto mientras el total quepa en 16 bits; no está demostrado en Lean.
- **Emitido y a mano:** A mano. No es un estimador: se cuentan vueltas en 4 líneas × 256 columnas por píxel si hay 64 cruces por píxel o más, y en 16 × 64 si hay menos.
- **Si falla:** Camino general: cruces ordenados, 16 líneas por fila.
- **PDFs que la rompen** (`python3 pruebas/rotos.py agujas`): par-impar, pocas, translucida (salta, y se mezcla bien), tiras-alineadas.
- **Tiempos:** en `medidas/resultado.md`. Medidos en un Ryzen 7 4800HS con Linux; el objetivo del plan es para un M1 Pro y **no se ha podido comprobar**.
