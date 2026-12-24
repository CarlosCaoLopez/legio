# Ruta `imagen` con predictor

Ryzen 7 4800HS, Linux, gcc 13.3, 23 y 24-12-2026. En un M1, sin medir. Tomas alternadas, un proceso por toma, mínimo / mediana en ms; todas en
`tiempos.jsonl`. La máquina tenía el escritorio abierto y `tiempos.py` avisó de carga en todas las tandas (de 2,6 a 8,3): casi todo es lo que dejan las pruebas
anteriores, pero los valores absolutos bailan. Vale la comparación dentro de cada tanda, no entre tandas.

## El problema

Las rondas nuevas (arena `a465783`) escriben la imagen con `/Predictor 15` y los cinco filtros de fila a partes iguales, en orden de azar. La ruta solo admitía flujos sin
`/DecodeParms`, y la página iba a MuPDF.

## El dibujo

Ronda 524751867, 46.341², 1000 px, contra la respuesta exacta de la arena (`referencia.ref_gigapixel`), en niveles de 0 a 255:

| | Media | Máxima | Píxeles a más de 1 |
|---|---|---|---|
| Ruta `imagen` | 0,23 | 0,50 | 0 |
| MuPDF (`MOTOR_RESERVA=1`) | 4,32 | 218 | 681.325 |

Con 3, 8 y 16 hilos sale el mismo dibujo byte a byte; con 1 hilo, 25 píxeles cambian en 1 nivel (la suma es en `float` y cambia el orden). La ruta queda en el redondeo a 8 bits. MuPDF no promedia todos los píxeles al reducir, así que no sirve de vara en este caso.

## Los tiempos

Gigapixel de la ronda 524751867, 1000 px, abrir y dibujar:

| | Hilos | Tomas | Antes | Ahora |
|---|---|---|---|---|
| Rama `tinta` (a la reserva) | 16 | **1** | 38680 | 2149 |
| Plan sencillo (`b3a7fae`) y final | 16 | 9 | 2821 / 2942 | 2154 / 2235 |
| Lo mismo, repetido al día siguiente | 16 | 9 | 3497 / 3534 | 2641 / 2676 |
| Plan sencillo (`b3a7fae`) y final | 8 | 9 | 3615 / 3711 | 2720 / 2808 |

Entre un día y otro cambia la máquina, no el código: las dos versiones tardan un 20 % más y la ganancia es la misma, 1,32×. Con la semilla 777001, sin predictor, eran 2275 / 2286. No es el mismo fichero, así que no se pueden restar.

## Qué se probó

Perfil con el plan de tres en tres: inflar, 76 %; sumar en casillas, 14 %; deshacer el predictor, 7 %.

| Cambio | Tomas | Antes | Después | Ganancia (mediana) | ¿Se queda? |
|---|---|---|---|---|---|
| Media y Paeth de tres en tres bytes, con el píxel de la izquierda en un registro | 11 | 3540 / 3560 | 3135 / 3159 | 1,13× | Sí |
| Sumar en la casilla de 24 en 24 bytes, sabiendo de antemano cuántos píxeles le tocan | 9 | 3130 / 3163 | 2793 / 2834 | 1,12× | Sí |
| Trozos de 2 MB en vez de 1 | 9 | 2263 / 2346 | 2214 / 2246 | 1,04× | Sí, si hay 64 MB o más por hilo |
| Lo mismo, con esa condición | 9 | 2302 / 2351 | 2149 / 2233 | 1,05× | Sí |

Sin probar: juntar la cabeza de un tramo con el anterior sin esperar por él, y deshacer dos filas a la vez con una columna de retraso. El predictor ya solo pesa un 7 %.

## Los demás casos

Contra la rama `tinta`, 9 u 11 tomas: empatan abismo (1,02×), malla, helipuerto, babel, fractal, guiones, oraculo, pergamino y firmamento (de 0,99 a 1,00×). La cebolla
salió a 1,07× sin usar la ruta: es ruido o colocación del código, no una mejora. **Ovillo y enigma, sin medir**: se cortó la tanda porque el enigma tarda unos 18 s por toma.

Memoria máxima, una toma cada una: 2,48 GB la final y 2,40 el plan sencillo. Casi todo es el fichero, de 2,26 GB, proyectado en memoria.
