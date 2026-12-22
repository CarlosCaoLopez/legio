# Ruta `mosaico`

Patrones de celdas. El código está en `motor/capas.c`.

- **Condición:** Celdas de 40 px o más: cada una en su sitio. Más pequeñas: una celda, dibujada una vez y repetida.
- **Lo que cuesta comprobarla:** Ninguno apreciable.
- **Teorema:** Ninguno. La cota del error al cortar niveles por debajo del píxel no está demostrada.
- **Emitido y a mano:** A mano. Los niveles anidados salen de la recursión, cada uno con su textura; el color medio aparece solo cuando la celda es menor que un píxel.
- **Juntas:** si las celdas no dejan huecos, lo que llega al borde se prolonga, el recorte lo corta y los bordes se suman: por la junta no asoma el fondo. **Límite conocido:** entre dos patrones distintos que se tocan dentro de una misma celda sí asoma algo (babel p. 2).
- **Si falla:** Demasiadas celdas: MuPDF.
- **PDFs que la rompen** (`python3 pruebas/rotos.py mosaico`): normal, menudo, girado, con-hueco, pisandose, sin-color, junta-*.
- **Tiempos:** en `medidas/resultado.md`. Medidos en un Ryzen 7 4800HS con Linux; el objetivo del plan es para un M1 Pro y **no se ha podido comprobar**.
