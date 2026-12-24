# Ruta `vuelo`

Ryzen 7 4800HS, Linux, gcc 13.3, 24-12-2026. La base es `f057617` (`ruta/ronda-nueva`). Página gigante girada, a 1008 px, tomas alternadas, un proceso por toma, mínimo / mediana en ms.
**La máquina no estaba libre** (carga de 5 a 15, con programas del usuario gastando 1,4 núcleos): valen las proporciones, no los valores. Todas las tomas, en `tiempos.jsonl`.
En un M1, sin medir.

| Hilos | Tomas | Base | `vuelo` | Ganancia (mediana) |
|---|---|---|---|---|
| 8 | 9 | 963 / 1006 | 634 / 648 | 1,55× |
| 8 | 11 | 922 / 953 | 594 / 636 | 1,50× |
| 16 | 9 | 860 / 922 | 553 / 607 | 1,52× |
| 16 | 11 | 813 / 844 | 554 / 596 | 1,42× |

Con 8 hilos, una toma por paso y la máquina con carga, según la crónica (solo orienta):

| Paso | Órdenes que quedan | Interpretar | Pintar |
|---|---|---|---|
| Base | 25,4 M | 519 a 614 | 181 a 189 |
| Motas | 13,4 M | 412 | 97 |
| Y hebras | 8,7 M | 281 | 99 |
| Y letras | 2,0 M | 67 | 39 |

Leer sube algo a cambio (433 a 475 en la base, 527 al final) y ya es el 80 % del tiempo.
Memoria máxima con 8 hilos: de 1,26 a 0,53 GB. CPU gastada con 8 hilos: de 7,0 a 4,6 s.

El dibujo cambia 1 nivel como mucho, en el 0,08 % de los píxeles (0,48 % en la página sin girar), y es el mismo byte a byte con 1, 3, 8 y 16 hilos. Con `MOTOR_SIN=vuelo` es el de la base.

## Los demás casos

Mínimo / mediana en ms, base contra `vuelo`: malla 1173 / 1240 y 1164 / 1200, fractal 406 / 427 y 406 / 429 (21 tomas); pergamino 6,3 / 7,1 y 6,2 / 6,8 (41 tomas). Empatan.
**Babel** salió a 0,97×, 0,93× y 0,93× por la mediana, con los mínimos iguales. Repetido con 60 tomas y tres versiones alternadas: 65,1 / 77,1 la base, 67,4 / 75,5 con la ruta y 65,6 / 78,1 con ella apagada. Es ruido:
esa página son tres dibujos y no pasa por este código. Helipuerto no se llegó a medir: tarda más de un minuto por toma y se paró.

## Lo que se probó

- **Copiar los números de cada orden con un bucle en vez de `memmove`:** en tres comparaciones, de 0,97× a 1,06×, sin acuerdo entre 8 y 16 hilos. Quitado.
- **Convertir a `double` desde un entero con signo al leer números:** 0,99× con 8 hilos y 1,02× con 16. Empate. Quitado.
- **Un lado por la raya entre dos píxeles, entero a uno de ellos:** en una cuadrícula alineada el error se sumaba (0,25 niveles de media en `tinta muy-fino`). Ahora, mitad y mitad.

## Lo que falta

- Se va en inflar (22 % de la CPU) y en leer números y operadores (27 %). Descomprimir dos trozos entrelazados por hilo no se ha probado.
- Al empezar la página, los trazos finos se guardan sin sumar cuando el hilo que los lee aún no sabe el grosor, que está en el trozo de otro.
