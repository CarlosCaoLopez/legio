# Ruta `reticula`

Mallas de triángulos en retícula (sombreado de tipo 5).

- **Condición:** Coordenadas de 8, 16 o 32 bits y colores de 8 o 16; RGB de dispositivo, sin `/Function`.
- **Lo que cuesta comprobarla:** Mirar el diccionario.
- **Teorema:** `Orden.pinta_eq`: en cada muestra gana el triángulo de número más alto, se pinten en el orden que se pinten.
- **Emitido y a mano:** Nada emitido. A mano: 9 muestras por píxel con un máximo atómico.
- **Si falla:** La página entera va a MuPDF.
- **PDFs que la rompen** (`python3 pruebas/rotos.py reticula`): con-funcion; y que no la rompen: colores-de-16, plegada, translucida, recortada.
- **Tiempos:** en `medidas/resultado.md`. Medidos en un Ryzen 7 4800HS con Linux; el objetivo del plan es para un M1 Pro y **no se ha podido comprobar**.
