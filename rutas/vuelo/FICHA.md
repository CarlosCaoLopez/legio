# Ruta `vuelo`

Una página enorme cuyo texto es casi todo dibujo diminuto. El hilo que infla y lee un trozo lo convierte ya en cobertura y tira las órdenes.

- **Condición:** El contenido se lee según se infla (ruta `corrido`), con más de un hilo y sin un `cm` por dibujo al principio. Se encogen tres cosas:
  - *Motas:* rellenos de un subcamino que caben en 2x2 píxeles, en estrella desde su centro y con una sola vuelta.
  - *Letras:* cadenas que caben en 2x2 píxeles, de 64 glifos con tinta o menos, entre paréntesis y sin escapes, con la fuente puesta en el mismo segmento y su código de un byte.
  - *Hebras:* subcaminos cerrados, a partir del 1.025.º seguido del mismo path, de un trazo de 1/128 de píxel o menos, sin guiones y con una matriz que no estire más de 4 veces.
- **Lo que se supone:** Cada trozo se lee sin saber qué hubo antes. Se supone la matriz y el estado de texto que quedan tras los primeros 64 KB. Al ejecutar cada racha se comprueba que son esos, bit a bit; en las hebras, además, que el path acaba en `S` o `s` y que el trazo era así de fino.
- **Si falla:** La página se lee y se dibuja otra vez con la ruta apagada (`MOTOR_SIN=vuelo` la apaga siempre). Lo que no se reconoce se queda como estaba y sigue el camino normal.
- **Teorema:** `Vuelo.lean`. `cuece_ok` y `cambia_ok`: con lo supuesto cierto, ejecutar lo encogido dibuja lo mismo, en el mismo orden, y deja el mismo estado. `grosor_ok`: el grosor se puede aplicar después de sumar los largos. `cabe_c`, con `Tinta.cabe_ok` y `Tinta.reparto_ok`: la suma no se desborda ni depende del reparto. **No está demostrado** que las cuatro áreas de una mota sean las del polígono, el redondeo, ni el error de poner la tinta en los píxeles del eje.
- **Emitido y a mano:** A mano.
- **En qué cambia el dibujo:** 1 nivel como mucho en las pruebas y en la página gigante. El camino normal llama a las mismas funciones, así que sale lo mismo con cualquier número de hilos.
- **PDFs que la rompen:** `python3 pruebas/corrido.py ./legio motas letras hebras`: matriz o estado de texto tardíos, matriz por dibujo, espacios y colores raros, contornos que se cruzan, recortes, `q` de más, y trazos que acaban siendo relleno, recorte o guiones.
- **Tiempos:** en `medidas/vuelo.md`. En un M1, sin medir.
