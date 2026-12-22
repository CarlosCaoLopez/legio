# Resultado

Ryzen 7 4800HS (8 núcleos, 16 hilos), Linux, gcc 13.3, `-O3 -march=native` según el `Makefile`. **No es la máquina de la arena (M1 Pro)**: ningún
objetivo del apartado 5 de `PLAN.md` queda validado, ni cumplido ni incumplido. Para compararse aquí solo está MuPDF 1.28.7, medido en esta misma
máquina; GoodhartPDF, KriptaPDF y Teseo no se han medido.

## Tiempos (semilla 777001, página a 1000 px, ms)

Rama `gigante`, 9 tomas alternadas con `2a9e585`, con la máquina libre (98-99 % parada antes y después). Gana en abismo (1,44×), helipuerto (1,86×), cebolla, fractal,
ovillo y pergamino (1,06-1,08×), y empata en lo demás. Con la máquina en uso los números suben: `bandas.md`.

Lema: tomas alternadas, un proceso por toma, 9 o más; todas en `tiempos.jsonl`. MuPDF: **una sola toma**, sirve para el orden de magnitud.

| Prueba | Lema, mínimo | Lema, mediana | MuPDF aquí | Objetivo del plan (M1 Pro) |
|---|---|---|---|---|
| gigapixel | 2275 | 2286 | 25 000 | 1200 |
| enigma | 739 | 774 | 286 000 | 280 (con GPU) |
| helipuerto | 416 | 423 | 21 000 | 220 |
| abismo | 637 | 642 | 17 300 | 190 |
| cebolla | 243 | 246 | error | 90 |
| infinito p. 982335 | 961 | 977 | 202 000 | 85 |
| infinito p. 999999 | 928 | 933 | 252 000 | 85 |
| infinito p. 1 | 839 | 845 | 73 800 | igualar 28 |
| malla | 870 | 879 | 17 800 | 115 |
| ovillo | 717 | 737 | más de 300 000 | 50 |
| firmamento | 462 | 463 | 171 600 | 50 |
| oraculo | 170 | 173 | 104 600 | igualar 6,5 |
| fractal | 309 | 314 | más de 300 000 | igualar 9,6 |
| babel p. 1 / p. 2 | 47 / 128 | 49 / 130 | más de 300 000 | igualar 3,5 / 13 |
| guiones | 12,2 | 12,3 | 450 | igualar 1,7 |
| pergamino p. 1 | 5,2 | 5,2 | – | – |

Los tiempos de aquí van de 1,8 a 35 veces por encima del objetivo. Una parte es la máquina, pero no se sabe cuánta: que en un M1 Pro se
alcancen esos objetivos es una hipótesis sin medir, y con distancias de 10 veces o más no es probable sin seguir trabajando.

## Fidelidad

Diferencia media con la respuesta calculada, de 0 a 255; nota = 1 − dif/16. Abismo y malla no tienen respuesta calculada.

| Semilla | Fidelidad | Peor caso |
|---|---|---|
| 777001 | **0,9610** con la rama `bloques`; 0,9581 antes | ovillo, 5,019 |
| 900001 (reservada) | 0,9541 | ovillo, 6,178 |
| 900002 (reservada) | 0,9550 | ovillo, 6,028 |
| 900003 (reservada) | 0,9608 | ovillo, 4,906 |
| 900004 (reservada) | 0,9521 | ovillo, 6,832 |
| 900005 (reservada) | 0,9556 | ovillo, 6,437 |
| 900006 (reservada, `85ecc39`) | 0,9561 | ovillo, 6,637 |
| 900007 (reservada, `85ecc39`) | 0,9589 | ovillo, 6,001 |

Lo que sube en `bloques`: helipuerto, 0,416 → 0,009, y babel p. 2, 0,848 → 0,597. Las cinco primeras reservadas no se han repetido con ella; las dos nuevas son suyas.

Las reservadas se midieron con `fa4e053`. El arreglo posterior del lector de números no cambia ni un byte de los 14 dibujos de la semilla 777001.

## La Media, calculada aquí

| Eje | Valor aquí | De dónde sale |
|---|---|---|
| Rendimiento | 1 | 16 de 16 sesiones terminadas |
| Interactividad | 0,946 | 5 tomas con la máquina libre: de 0,941 a 0,947 |
| Fidelidad | 0,959 | semilla 946261166 a 1008 px, 14 sesiones |
| Estabilidad | 1 | 29 casos y 150 de 150 mutaciones |
| Conformidad | 1 | 56 de 56 |
| **Media** | **0,981** | mediana de 5 tomas; de 0,9800 a 0,9812 |

Es la arena del 22-12-2026 (`eb1f389`), con una semilla al azar. Con la de antes y la semilla 777001 (fidelidad 0,961), 10 tomas dan de 0,9820 a 0,9826.

**La puerta de la fase 7 pide 98 % y en esta máquina se cumple, por una o dos décimas.** Una de las 5 tomas da 0,97996. En el M1 Pro de la arena es una hipótesis. Lo que
más falta es el ovillo (nota 0,641), que aquí se dibuja exacto y en la referencia es un modelo, y el gigante: 0,7 s frente a los 0,3 s de la nota máxima.

- Interactividad: scroll 1,8 ms, salto 5-10, zoom 11, gigante 693-734.
- En una versión anterior, una toma suelta, la primera tras la batería, dio 0,61 (salto 107 ms). No se repitió en las 8 siguientes. `salto` es una sola toma en frío; lo más
  probable es la caché de disco, **sin comprobar**.
- MuPDF tal cual, aquí: 8 sesiones de 16, 55 de 56 y 27 de 27.
