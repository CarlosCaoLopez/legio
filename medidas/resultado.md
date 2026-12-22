# Resultado

Ryzen 7 4800HS (8 núcleos, 16 hilos), Linux, gcc 13.3, `-O3 -march=native` según el `Makefile`. **No es la máquina de la arena (M1 Pro)**: ningún
objetivo del apartado 5 de `PLAN.md` queda validado, ni cumplido ni incumplido. Para compararse aquí solo está MuPDF 1.28.7, medido en esta misma
máquina; GoodhartPDF, KriptaPDF y Teseo no se han medido.

## Tiempos (semilla 777001, página a 1000 px, ms)

**De la versión `d5a02ec`.** La rama `bloques` es más rápida en abismo, helipuerto y pergamino, pero falta medirla con la máquina libre.

Lema: tomas alternadas, un proceso por toma, 9 o más; todas en `tiempos.jsonl`. MuPDF: **una sola toma**, sirve para el orden de magnitud.

| Prueba | Lema, mínimo | Lema, mediana | MuPDF aquí | Objetivo del plan (M1 Pro) |
|---|---|---|---|---|
| gigapixel | 2834 | 2882 | 25 000 | 1200 |
| enigma | 743 | 775 | 286 000 | 280 (con GPU) |
| helipuerto | 1611 | 1630 | 21 000 | 220 |
| abismo | 1295 | 1315 | 17 300 | 190 |
| cebolla | 280 | 296 | error | 90 |
| infinito p. 982335 | 1022 | 1040 | 202 000 | 85 |
| infinito p. 999999 | 975 | 984 | 252 000 | 85 |
| infinito p. 1 | 871 | 886 | 73 800 | igualar 28 |
| malla | 887 | 900 | 17 800 | 115 |
| ovillo | 772 | 793 | más de 300 000 | 50 |
| firmamento | 457 | 460 | 171 600 | 50 |
| oraculo | 170 | 171 | 104 600 | igualar 6,5 |
| fractal | 372 | 383 | más de 300 000 | igualar 9,6 |
| babel p. 1 / p. 2 | 54 / 129 | 57 / 137 | más de 300 000 | igualar 3,5 / 13 |
| guiones | 18 | 19 | 450 | igualar 1,7 |
| pergamino p. 1 | 10,6 | 11,0 | – | – |

Los tiempos de aquí van de 2,4 a 40 veces por encima del objetivo. Una parte es la máquina, pero no se sabe cuánta: que en un M1 Pro se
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

Lo que sube en `bloques`: helipuerto, 0,416 → 0,009, y babel p. 2, 0,848 → 0,597. Las reservadas no se han repetido con ella.

Las reservadas se midieron con `fa4e053`. El arreglo posterior del lector de números no cambia ni un byte de los 14 dibujos de la semilla 777001.

## La Media, calculada aquí

| Eje | Valor aquí | De dónde sale |
|---|---|---|
| Rendimiento | 1 | 16 de 16 sesiones terminadas |
| Interactividad | 0,79 | 4 tomas del binario final alternadas con el anterior: 0,77-0,79 |
| Fidelidad | 0,958 | semilla 777001; 0,952-0,961 en las reservadas |
| Estabilidad | 1 | 27 de 27, también con ASan |
| Conformidad | 1 | 56 de 56 |
| **Media** | **≈ 0,95** | |

**La puerta de la fase 7 pide 98 % y aquí no se cumple.** Faltan 3 puntos. La interactividad podría subir en un M1 Pro (es una hipótesis); la fidelidad no
depende de la máquina: aun con interactividad 1, la Media se quedaría en 0,992 con esta fidelidad, y con la interactividad de aquí no pasa de 0,96 ni
con fidelidad perfecta. Es decir, **lo que falta es sobre todo la interactividad**.

- Interactividad: scroll 4 ms, salto 11-17, zoom 28-30, gigante 1295-1355. MuPDF aquí: 0,38.
- Una toma suelta, la primera tras la batería, dio 0,61 (salto 107 ms). No se repitió en las 8 siguientes. `salto` es una sola toma en frío; lo más
  probable es la caché de disco, **sin comprobar**.
- MuPDF tal cual, aquí: 8 sesiones de 16, 55 de 56 y 27 de 27.
