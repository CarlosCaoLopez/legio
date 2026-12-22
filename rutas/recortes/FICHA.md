# Ruta `recortes`

Muchos recortes circulares encadenados, con la página pintada de un color opaco entre uno y otro.

- **Condición:** 64 recortes seguidos o más, cada uno un círculo (8 arcos o más: el contorno no se separa 0,01 px) que cuelga del anterior; rellenos opacos, Normal, sin máscara, que cubren el lienzo.
- **Lo que cuesta comprobarla:** Una mirada por relleno.
- **Teorema:** `Orden.recorta_ok` (el color de una muestra es el último antes del primer recorte que la deja fuera); `Disco.tesela_ok` (si el centro de la tesela más su media diagonal cabe en el círculo del grupo, está dentro de todos) y `Disco.lejos_ok` (lo contrario).
- **Emitido y a mano:** Nada emitido. A mano: grupos de 16 y 256 con un margen de 0,002 px por el redondeo del `float`; los teoremas son sobre enteros y ese margen no está demostrado.
- **Si falla:** Camino general: cada recorte es un grupo que se mezcla una vez al salir.
- **PDFs que la rompen** (`python3 pruebas/rotos.py recortes`): concavo, no-cubre, q, par-impar, translucido, pocos.
- **Tiempos:** en `medidas/resultado.md`. Medidos en un Ryzen 7 4800HS con Linux; el objetivo del plan es para un M1 Pro y **no se ha podido comprobar**.
