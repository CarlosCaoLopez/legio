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
