# Ruta `corrido`

Leer el contenido según se infla, sin escribir el texto entero. Se apaga con `MOTOR_SIN=corrido`.

- **Condición:** Algún flujo del contenido ocupa 4 MB comprimidos o más y es Deflate con un `/Length` de verdad, hay dos hilos o más, y el contenido acaba sin nada a medias. Cada segmento empieza detrás de algo que parece un operador; lo que queda entre el último final de orden de uno y el principio del siguiente tiene que leerse solo y acabar justo ahí, sin operandos, cadena, lista ni comentario abiertos.
- **Lo que cuesta comprobarla:** Leer en serie esos restos: unos bytes por segmento.
- **Teorema:** `Corrido.partes_ok`: leer un pedazo, tirar lo anterior al último final de orden y seguir con la cola más el pedazo siguiente suelta lo mismo que leerlo todo seguido. `Flate.trozos_ok`: segmentos y restos que cosen son la lectura en serie.
- **Leer por palabras:** vale con y sin la ruta. `Hojas.primeros_ok` (correr las primeras cifras a su sitio da el mismo número) y `Hojas.juntaBits_ok` (los avisos de 8 bytes, en 8 bits), los dos con `bv_decide` en parte. Que ir de palabra en palabra suelte lo mismo que ir byte a byte está probado con `pruebas/lectura.c`, no demostrado. `-DSIN_INDICE` lo apaga al compilar.
- **Emitido y a mano:** De la ruta, nada emitido; de leer por palabras, `junta_bits` en `gen/hojas.h`. A mano: `lee_tramo` con `sigue`, `recibe_` y `lee_partes` en `motor/orden.c`. El teorema supone un lector que suelta la orden al ver el byte de detrás; que `lee_tramo` se porte así está probado, no demostrado.
- **Memoria:** Del texto solo se guardan los operandos que no son números, en el sitio que les tocaría. Los vectores de cada tramo salen de losas de 16 MB del hilo, con páginas de 2 MB en Linux.
- **Inflar con fichas:** lo inflado con marcas da vueltas en un anillo y se guardan los literales y, por copia, 4 bytes. Vale por `Flate.infla_mas`, `marcadores_ok` y `ventana_ok`; que la ficha guarde bien la copia está probado contra zlib, no demostrado.
- **Si falla:** Se tira lo leído y se va por el camino normal: inflar entero y leer después. Pasa con `BI`, con operadores que no conoce, con flujos rotos, con un megabyte seguido sin un final de orden y con segmentos que no cosen.
- **PDFs que la rompen** (`python3 pruebas/corrido.py`; con 2, 3 y 16 hilos y sin la ruta, los mismos bytes): 30 contenidos de unos 3 MB comprimidos con comentarios, cadenas, listas y operandos en los cortes, números partidos entre flujos, flujos truncados y flujos rotos. `MOTOR_CORRIDO=1` la fuerza en cualquier contenido: las 1.133 páginas del corpus, iguales.
- **Tiempos:** `medidas/corrido.md` y `medidas/lectura.md`.
