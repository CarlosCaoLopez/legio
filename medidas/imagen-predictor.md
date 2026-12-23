# Ruta `imagen` con predictor

Ryzen 7 4800HS, Linux, gcc 13.3, 23-12-2026. **Los tiempos están sin medir**: la máquina estaba en uso. Las órdenes pendientes, abajo.

## El problema

Las rondas nuevas (arena `a465783`) escriben la imagen con `/Predictor 15` y los cinco filtros de fila a partes iguales, en orden de azar. La ruta solo admitía flujos sin
`/DecodeParms`, y la página iba a MuPDF.

## El dibujo

Ronda 524751867, 46.341², 1000 px, contra la respuesta exacta de la arena (`referencia.ref_gigapixel`), en niveles de 0 a 255:

| | Media | Máxima | Píxeles a más de 1 |
|---|---|---|---|
| Ruta `imagen` | 0,23 | 0,50 | 0 |
| MuPDF (`MOTOR_RESERVA=1`) | 4,32 | 218 | 681.325 |

La ruta queda en el redondeo a 8 bits. MuPDF no promedia todos los píxeles al reducir, así que no sirve de vara en este caso.

## Lo que falta por medir

Las tomas sueltas con la máquina cargada (prioridad baja) no cuentan. Se han hecho dos versiones, en commits separados, y la segunda solo se queda si gana un 2 % o más:

- **`b3a7fae`, plan sencillo:** los cinco filtros, byte a byte.
- **La siguiente, media y Paeth de tres en tres bytes** (`de_tres` en `predictor.c`): el píxel de la izquierda va en un registro. **Sin medir.** Si no gana, se quita entera: nada más depende de ella.

Dos hipótesis más, sin probar: juntar la cabeza de un tramo con el anterior sin esperar por él, y deshacer dos filas a la vez con una columna de retraso.
