# Propuesta para pdf-arena (borrador, sin enviar)

Nada de esto se ha publicado. Falta, y lo decide quien firma: el repositorio público, la etiqueta, el autor y abrir el PR.

## Ficha: `medir/contrincantes/lema.json`

La de `adaptador/lema.json`, más `"autor"` y `"repo"` cuando existan. El nombre «Lema» es provisional: solo aparece en esa ficha, en el `Makefile`
y en `adaptador/principal.c`.

## Receta, para `compilar()` de `medir/arena.py`

    git clone --branch ETIQUETA --depth 1 REPO fuentes/lema
    cd fuentes/lema && terceros/mupdf.sh .trabajo && make && cp lema ../../lectores/bin/lema

Con ASan, para `estabilidad.py --asan`: `ASAN=1 terceros/mupdf.sh .trabajo && make asan`, y `lema-asan` va a `lectores/bin-asan/lema`.
MuPDF se baja de mupdf.com y se comprueba su SHA-256. Si la arena prefiere su propio tar: `MUPDF_TAR=fichero`.

## Párrafo

Lema es un motor en C (AGPL-3.0) con MuPDF 1.28.7 de reserva; de MuPDF usa también la lectura del fichero, los objetos y las fuentes. Antes del
reloj solo crea los hilos y los contextos: el PDF se abre con el reloj en marcha. Tiene rutas rápidas para rachas de puntos, polinomios iterados
módulo p, recortes circulares encadenados, árboles de páginas en cadena, rellenos con cientos de miles de aristas, imágenes que se reducen sin
guardarse, mallas en retícula, funciones con bloques repetidos y
contenidos muy largos, que se interpretan por trozos en paralelo. Cada una comprueba una propiedad de los datos y, si no se cumple, sigue el
camino normal; ninguna mira nombres, semillas ni comentarios, y todas se pueden apagar con `MOTOR_SIN`. En Lean 4 están demostrados el cosido
del inflado por trozos, la forma normal de las rondas, la búsqueda en la cadena de páginas, el orden de pintado, el
recorte por convexos y el estado gráfico con el que empieza cada trozo; el
resto del C está probado, no demostrado. Es aproximado: la cobertura (16 líneas por fila; 4 en rellenos con más de 64 cruces por píxel; 64 muestras en puntos
y recortes, 9 en la malla), los grupos repetidos, que se guardan ya dibujados y se remuestrean, y los guiones mucho menores que un píxel, que se
pintan con su proporción de tinta. El ovillo se dibuja contando vueltas, no con el modelo `1 − exp(−área)` de la referencia, y por eso queda a entre
5 y 7 niveles de ella. No usa Metal. Está hecho y medido en Linux x86-64; **en un Mac no se ha compilado ni medido**.
