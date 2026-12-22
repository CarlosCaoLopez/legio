# Ruta `discontinua`

Trazos con guiones. El código está en `motor/escena.c`.

- **Condición:** Periodo mucho menor que un píxel: el trazo continuo con la proporción de guion como opacidad. Si no, guion a guion.
- **Lo que cuesta comprobarla:** Una división por trazo.
- **Teorema:** `Guion.tono_ok`: en cualquier ventana de la línea, la tinta de verdad y la del tono medio se separan como mucho medio periodo. Sobre enteros y a lo largo de una línea; no habla de esquinas ni de remates (con remate no se usa).
- **Emitido y a mano:** A mano.
- **Si falla:** Guion a guion; si son demasiados, MuPDF.
- **PDFs que la rompen** (`python3 pruebas/rotos.py discontinua`): medio-pixel, visible, remate-redondo, remate-que-tapa.
- **Tiempos:** en `medidas/resultado.md`. Medidos en un Ryzen 7 4800HS con Linux; el objetivo del plan es para un M1 Pro y **no se ha podido comprobar**.
