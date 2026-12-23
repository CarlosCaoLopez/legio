# Ruta `tinta`

Ryzen 7 4800HS, Linux, gcc 13.3, 23-12-2026. `main` es `65e6260`. Ronda 524751867 a 1008 px, 11 tomas alternadas, un proceso por toma, mínimo / mediana en ms.
La máquina tenía el navegador abierto. En un M1, sin medir. Todas las tomas, en `tiempos.jsonl`.

| Página gigante | Hilos | `main` | `tinta` | Ganancia (mediana) |
|---|---|---|---|---|
| Girada (como las rondas nuevas) | 16 | 903 / 916 | 673 / 691 | 1,33× |
| Girada | 8 | 967 / 973 | 752 / 764 | 1,27× |
| Recta | 16 | 697 / 708 | 676 / 691 | 1,02× |
| Recta | 8 | 731 / 739 | 720 / 734 | 1,01×, empate |

Memoria máxima con 8 hilos, una toma, antes de afinar las cajas: girada, de 2,57 a 1,25 GB; recta, de 1,46 a 1,38 GB. El dibujo cambia 1 nivel como mucho, en el 0,35 % de los píxeles, y es
el mismo byte a byte con 1, 3 y 16 hilos.

TSan, con `setarch -R`: 9 pasadas de `corrido.py` (finos) y la página girada, 0 avisos. Sin `setarch -R` muchas pasadas ni arrancan, y 0 avisos no dice nada.

En el eje de la arena, una pasada: 0,94 (scroll 2 ms, salto 5, zoom 11, gigante 732).

## Lo que se probó

- **Marco recto como dos cajas (la de fuera menos el hueco), por filas:** 1,04× en la recta. Se queda. Sin eso, la recta perdía un 2 % con `main`.
- **Polígono que cabe entero en un píxel, con una sola suma:** 0,99× en la girada. Quitado.

## Los demás casos

9 tomas. Empatan fractal, ovillo y malla; guiones y pergamino salen a 1,04×. **La cebolla salió a 0,92× y 0,93×**, y no usa la ruta. `pinta.o`, donde se va el tiempo, es
idéntico byte a byte en los dos binarios. Con `-falign-functions=64` en los dos, empatan (0,98×): lo más probable es la colocación del código. Esa opción sola no
mejora `main` (1,01×), así que no se añade.

## Lo que se encontró de paso, y ya estaba en `main`

- **Gigapixel:** con la arena nueva (`a465783`) va a la reserva por «imagen con otro filtro» y tarda 41 s; la semilla 777001 daba 2,3 s. Hace fallar también la metamórfica, aunque el dibujo está bien.
- **Cebolla:** de 0,24 a unos 7 s. Los recortes vienen ahora en tandas de 2.000 a 6.000, con algo entre medias.
