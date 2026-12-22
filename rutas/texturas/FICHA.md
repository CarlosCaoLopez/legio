# Ruta `texturas`

Formularios y celdas que se repiten, guardados ya dibujados (`formulario` en el plan). El código está en `motor/capas.c`.

- **Condición:** Grupo aislado con número de objeto, menos de 300 px de lado, coste estimado > 3.000. La clave guarda objeto, matriz, tamaño y estado.
- **Lo que cuesta comprobarla:** Una búsqueda por uso.
- **Teorema:** Ninguno. Es una aproximación por muestreo: 3,4 texeles por píxel o más en la página, y nunca se amplía una textura pequeña.
- **Emitido y a mano:** A mano.
- **Si falla:** El grupo se dibuja en su sitio.
- **PDFs que la rompen** (`python3 pruebas/rotos.py texturas`): grande; con multiplica, translucida y girada tiene que saltar y salir igual.
- **Tiempos:** en `medidas/resultado.md`. Medidos en un Ryzen 7 4800HS con Linux; el objetivo del plan es para un M1 Pro y **no se ha podido comprobar**.
