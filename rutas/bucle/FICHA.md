# Ruta `bucle`

Funciones PostScript con el mismo bloque escrito muchas veces. El código está en `motor/funcion.c`.

- **Condición:** 8 `if`/`ifelse` o más de primer nivel; se agrupan los trozos cuya forma compilada es idéntica, constantes incluidas. Un bloque distinto queda fuera de la repetición y se ejecuta en su sitio.
- **Lo que cuesta comprobarla:** Un resumen por trozo y una comparación completa.
- **Teorema:** Ninguno. El corte por ciclo exige que el estado se repita bit a bit, salvo contadores enteros que se cuentan aparte. `Disco.lean` no se ha hecho, y por eso no hay certificado de órbita: solo ciclos comprobados.
- **Emitido y a mano:** A mano.
- **Si falla:** Se ejecutan todos los trozos, uno detrás de otro.
- **PDFs que la rompen** (`python3 pruebas/rotos.py bucle`): constante, limite, pocas.
- **Tiempos:** en `medidas/resultado.md`. Medidos en un Ryzen 7 4800HS con Linux; el objetivo del plan es para un M1 Pro y **no se ha podido comprobar**.
