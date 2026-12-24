# Ruta `recortes` con cualquier contorno

Ryzen 7 4800HS, Linux, gcc 13.3, 24-12-2026. «Antes» es `6d9bfb8`. Ronda 524751867 a 1008 px, tomas alternadas, un proceso por toma, mínimo / mediana en ms.
`banco/tiempos.py` avisó en todas las tandas de que la carga media (1 min) pasaba de 2: en esta máquina se compilaba y probaba justo antes de cada una. En un M1, sin medir. Todas, en `tiempos.jsonl`.

| Caso | Hilos | Tomas | Antes | Ahora | Ganancia (mediana) |
|---|---|---|---|---|---|
| cebolla | 16 | 9 | 8.813 / 8.924 | 332 / 335 | 26,7× |
| cebolla | 8 | 9 | 10.115 / 10.740 | 359 / 364 | 29,5× |
| abismo | 16 | 11 | 825 / 827 | 829 / 834 | 0,99×, empate |
| pergamino | 16 | 11 | 5,7 / 5,8 | 5,7 / 5,8 | 1,00×, empate |
| fractal | 16 | 11 | 343 / 349 | 344 / 350 | 1,00×, empate |
| malla | 16 | 11 | 1.046 / 1.053 | 1.029 / 1.045 | 1,01×, empate |

No vuelve a los 243 / 246 de la semilla 777001, que eran 100.000 círculos: aquí la mitad de los recortes son cóncavos de 16 lados. De los ~335, unos 50 son leer, 100 interpretar (en un hilo) y 185 pintar.

## La causa

De los 100.000 recortes, 50.000 son círculos y 50.000 contornos cóncavos de 16 lados (30.000 no nulos y 20.000 par-impar, según una muestra de uno de cada 50). La ruta solo admitía círculos: la cadena se cortaba en cada vuelta
de contornos, y esos 50.000 se abrían uno a uno en cada banda. Los `q Q` vacíos, los `BDC`/`EMC` y el cambio de `W` a `W*` no cortaban nada.

## El dibujo

Contra la respuesta que calcula la arena (`medir/referencia.py`), en niveles de 0 a 255. Igual byte a byte con 1, 3 y 16 hilos.

| Semilla | | Error medio | Máximo | Píxeles a más de 16 |
|---|---|---|---|---|
| 524751867 | antes | 1,020 | 135 | 23.038 |
| 524751867 | ahora | 0,216 | 15 | 0 |
| 2 | antes | 0,951 | 133 | 20.768 |
| 2 | ahora | 0,213 | 14 | 0 |

## Lo que se probó

11 tomas. Las tres filas de teselas, contra 64-16-4; las demás, contra la de encima que se quedó. Un cambio de colocación del código mueve este caso hasta un 7 %, así que las dos últimas se miraron también con un hilo.

| Cambio | 16 hilos | 1 hilo | |
|---|---|---|---|
| Teselas 32-8-4 en vez de 64-16-4 | 1,04× | – | Se queda |
| Teselas 32-8-2 | 1,02× | – | Quitado: menos que la de arriba |
| Dos niveles, 64-8 | 0,76× | – | Quitado |
| Con la misma normal, saltar los cortes menos hondos que el último | 1,02× | 1,03× | Se queda, por los pelos con 16 hilos |
| Máscara de 64 muestras sin pasar por bytes | 1,04× | 1,08× | Se queda |
| Esa máscara con una tabla de bits | 0,98× | – | Quitado: empate y más código |

Con un hilo, el píxel se lleva el 60 % de las teselas: unos 2.200 ciclos y 33 cortes con su máscara, antes de los dos últimos cambios.

## Lo que se encontró de paso, y ya estaba

**Lados horizontales.** La lista de lados de una geometría no los guarda, y `visible()` sacaba de ella la caja de lo que se ve. Si uno cruzaba el lienzo con los dos extremos fuera, el dibujo desaparecía
o lo llenaba todo. Arreglado en `motor/pinta.c`; casos `horizontal-que-cruza` (error medio de 42,5 a 0,000) y `horizontal-a-media` (de 63,75 a 0,083).

## Lo que queda

- El camino normal con miles de recortes abiertos sigue costando lo mismo. Un relleno que no cubre, o un recorte de más de 64 lados, a mitad de una cadena larga vuelve a los segundos.
- Interpretar los recortes va en un hilo (`orden que no se reparte`): unos 100 ms.
