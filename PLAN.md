# Plan: un motor para pdf-arena, con Lean y C al límite

Escrito el 22-12-2026 contra el commit `8b977ca` de la arena. Reglas, máquina, datos, medidas y fuentes: `DATOS.md`. Normas de trabajo para Claude Code: `CLAUDE.md`.

## 1. Lo que cambia el plan

**La nota deja de premiar la velocidad muy pronto.** La Media son cinco ejes, y en ninguno cuenta ir más rápido que unos umbrales que KriptaPDF ya cumple (2, 10, 15 y 300 ms en Interactividad; 5 minutos en el resto). El primero tiene un 95 %. Lo que falta hasta el 100 % es dibujar bien, no correr: casi 3 de los 4 puntos que le puedes sacar son de Conformidad, y los da MuPDF. A partir de ahí, cada milisegundo solo mueve las tablas de cada prueba. Por eso hay dos metas, en este orden: **≈99 % de Media** y, después, **el primer puesto en cada tabla**.

**En la arena no hay bare metal.** Tu programa es un proceso de macOS que lanza un script. Se puede dejar de usar casi todo lo que hay en medio (`malloc`, `printf`, copias, hilos dormidos, fallos de página), pero no el sistema. El apartado 9 dice qué se puede saltar y qué no.

**La máquina arranca en frío.** Es un M1 Pro, probablemente de 8 núcleos (6 de rendimiento y 2 de eficiencia). Los núcleos de rendimiento esperan a 600 MHz y tardan unos 70 ms en pasar de 3 GHz. En las pruebas que duran 5 ms, eso y despertar hilos pesan más que cualquier truco de caché.

**En las pruebas grandes, el trabajo es descomprimir y leer.** El helipuerto son 789 MB de texto para pintar puntos. Ese trabajo lo comparten cinco de ellas: es lo primero que hay que hacer bien.

**Lean quita trabajo; no acelera instrucciones.** Un teorema permite saltarse cálculo con garantías: las 100.000 rondas del enigma pasan a 50.000 pasos y salen 2,5 veces más rápido. Pero un truco demostrado, unas 4 veces más rápido suelto, ha salido **más lento** dentro de un lector completo. Se demuestra que es correcto y se mide que es rápido: son dos puertas distintas.

**Nada de esto se ha ejecutado en un Mac.** Los teoremas están comprobados. Los tiempos míos son de un Xeon x86, y los objetivos, estimaciones. La fase 0 existe para corregirlos.

## 2. Cómo ejecutarlo con Claude Code

```sh
mkdir motor-pdf && cd motor-pdf && git init
unzip ~/Downloads/plan-pdf-arena.zip       # deja aquí PLAN.md, DATOS.md, CLAUDE.md, lean/ y pruebas/
git clone https://github.com/devruso-php-caca/pdf-arena.git ../pdf-arena
claude
```

Primer mensaje:

> Lee PLAN.md y DATOS.md. Haz la fase 0 entera y para en su puerta: enséñame la tabla de decisiones con lo que ha salido en esta máquina.

Después, una sesión nueva por fase, y una por ruta en la fase 5:

> Sigue con la fase N de PLAN.md. No des por buena la puerta sin enseñarme las órdenes que has ejecutado y sus números.

> Haz la ruta `recortes` (8.5), empezando por su ficha.

Cada fase acaba en una **puerta** con algo que se puede ejecutar. Si una puerta falla, se arregla o se cambia el plan por escrito; no se sigue.

### Lo que te toca decidir a ti

Si no dices nada, se sigue la propuesta.

| Decisión | Lo que propongo | La otra opción |
|---|---|---|
| Motor de reserva | MuPDF 1.28.7, compilado desde su código: 55 de 56 en Conformidad y 26 de 26 en Estabilidad sin hacer nada. Es **AGPL-3.0**: el conjunto se publica con esa licencia (no soy abogado) | PDFium, con licencia permisiva y la misma Conformidad, pero solo acaba 3 de 16 pruebas y compilarlo desde el código pide las herramientas de Google |
| El ovillo | Dibujar con un estimador declarado y corregido con píxeles exactos, y **proponer al autor una respuesta exacta** (la suya es un modelo; ver `DATOS.md`, apartado 4) | Dibujo exacto: más lento y hoy con peor nota, 0,70 en esa prueba |
| Qué va antes del reloj | Lo mismo que hace Teseo: crear hilos, reservar memoria y preparar tablas. Nunca abrir el PDF. Dicho en el README del adaptador | Además, tener los núcleos girando para que suba el reloj: **pregunta antes al autor** |
| GPU | Solo para el enigma, y solo si compensa contando el arranque en frío | Ninguna: menos código que revisar y el enigma en ~0,85 s |

## 3. Decisiones ya tomadas

- **C con extensiones de clang** (`-std=gnu17`), intrínsecas NEON y nada de C++. El estándar no da velocidad: se elige por los atómicos, la alineación y `static_assert`. La velocidad sale de los datos, de las opciones y de lo que no se hace.
- **Lean 4.35.0, sin Mathlib.** Los ocho ficheros se comprueban en segundos, no hay dependencias y es la versión que usa LNSym.
- **El C generado se guarda en `gen/`** y se compara en cada compilación tuya. La arena no necesita Lean para compilar tu motor.
- **Hilos, no procesos.** Un proceso cuesta más de crear, no comparte la memoria ya preparada y la arena suma la de todo el grupo. No hay ninguna etapa en la que gane.
- **Tu repositorio, no el suyo.** En la arena solo entran el adaptador, la ficha y la receta.

## 4. La idea: una ruta por propiedad de los datos

Una **ruta** es un camino rápido que solo se usa cuando el PDF cumple una condición barata de comprobar. Es lo que hace el proyecto del vídeo y es también la norma de la arena.

```
modelo en Lean ─ condición ─ plan ─ teorema: si se cumple la condición, plan = modelo
                    │          │
                    ▼          ▼
            comprobación    C rápido   emitido por Lean o escrito a mano siguiendo el plan
                    │
        ¿se cumple? ── no ──► motor de reserva (o la misma ruta, en serie)
```

Lo que ya está demostrado y lo que ahorra:

| Condición que comprueba el C | Coste de comprobarla | Trabajo que desaparece | Teorema |
|---|---|---|---|
| Cada trozo de Deflate acaba en el bit donde empezó el siguiente, y ninguna copia sale de los 32 KB | una comparación por trozo | esperar al trozo anterior | `Flate` |
| Ningún trozo de contenido cierra más `Q` de los que había abiertos | un entero por trozo | leer el contenido en serie | `Trozos` |
| Opaco, modo Normal, sin máscara | tres campos del estado gráfico | mezclar en orden; pintar lo tapado | `Orden`, `Oclusion` |
| Mismo color opaco | una comparación | el orden entre hilos | `Orden.mismo_color` |
| Las cuatro esquinas de la tesela, dentro del recorte convexo | cuatro evaluaciones | evaluar ese recorte en cada píxel | `Convexo` |
| Nueve igualdades módulo p por paso, y p ≤ 5787 | al compilar la función, una vez | la mitad de las rondas y toda la aritmética entera | `Rondas` |
| El `/Count` de cada nodo es el de su hijo más 1, sin repetidos | una comparación por nodo, en cualquier orden | bajar un millón de niveles | `Cadena` |

**¿Y el benchmark entero en Lean?** El modelo, las condiciones y los planes, sí. El código que corre, no: compilar Lean directamente sale caro (el Deflate demostrado de `lean-zip` descomprime unas 2,5 veces más despacio que libdeflate). Lean decide qué se puede saltar y emite las piezas pequeñas; el bucle caliente es C, y se comprueba contra lo demostrado.

Las rutas se llaman por la propiedad (`puntos`, `rondas`, `recortes`), nunca por el fichero. Tienen que dispararse también con PDFs que no haya escrito `generar.py`.

**Ficha de cada ruta** (`rutas/<nombre>/FICHA.md`), que es lo que se revisa: condición, qué cuesta comprobarla, teorema, qué parte del C está emitida y cuál es a mano, qué pasa si falla, el PDF que la rompe y los tiempos.

## 5. Objetivos

Milisegundos de página a 1000 px en la máquina de la arena.

- **Mejor hoy**: publicado.
- **Suelo de hoy**: la CPU que gasta ese mismo motor, repartida sin perder nada (÷ 7,35 núcleos). Lo que se ganaría solo con hilos.
- **Presupuesto**: mis cuentas de ciclos, de optimista a prudente, con el reloj ya arriba. No es una medida.
- **Objetivo**: lo que tiene que dar la puerta de la ruta.

| Prueba | Mejor hoy | Suelo de hoy | Presupuesto | Objetivo | Aquí, Ryzen (mín. / mediana) |
|---|---|---|---|---|---|
| gigapixel | 1560 | 1290 | 930-1250 | **1200** | 2275 / 2286; con predictor, 2154 / 2235 y otro día 2641 / 2676 |
| enigma | 542 | – | 230-280 con GPU, 850 sin ella | **280** | 739 / 774, sin GPU |
| helipuerto | 352 | 255 | 150-240 | **220** | 416 / 423 |
| abismo | 339 | 253 | 135-210 | **190** | 637 / 642; girado, 673 / 691; leer por palabras y fichas, 690 / 694 (el mismo día, antes 766 / 778); con la ruta `vuelo` (24-12), 513 / 534, contra 847 / 888 del 23-12 |
| cebolla | 195 | 135 | 45-90 | **90** | 243 / 246 con la 777001; con estrellas (524751867), 332 / 335; el 24-12, 374 / 396 |
| infinito, página honda (abrir + página) | 118 | 89 | 55-80 | **85** | p. 982335: 961 / 977; p. 999999: 928 / 933 |
| malla | 133 | 99 | 95-140 | **115** | 870 / 879 |
| ovillo | 79 | 48 | 25-45 con estimador | **50** | 717 / 737, exacto |
| firmamento | 68 | 54 | sin calcular | **50** | 462 / 463 |
| infinito p. 1 (abrir + página) | 28 | | mandan la rampa y los hilos | igualar | 839 / 845 |
| oraculo, fractal, babel, guiones | 6,5 · 9,6 · 3,5 y 13 · 1,7 | | mandan la rampa y los hilos | igualar | 170 / 173 · 309 / 314 · 47 / 49 y 128 / 130 · 12 / 12 |
| pergamino: pasar / primera / 4000 px | 1,3 / 3,8 / 8,6 | | umbral de la nota: 2 / 10 / 15 | **≤ 2 / 10 / 15** | 1,8 / 5-10 / 11 |

> **Estado:** la última columna es de un Ryzen 7 4800HS. **Ningún objetivo está validado**: son para un M1 Pro y no se ha medido en ninguno (`medidas/resultado.md`).

De dónde sale el presupuesto de los tres grandes de texto e imagen (ms):

| | Inflar (11,5-15 ciclos por símbolo) | Leer (1,5-2,9 ciclos por byte) | Dibujar |
|---|---|---|---|
| helipuerto | 59-77 | 64-123 | 24-42 |
| abismo | 50-65 | 43-84 | 40-59 |
| gigapixel | 828-1080 | – | 104-173 |

Si la fase 0 mide otra cosa, se rehace esta tabla antes de seguir.

## 6. Arquitectura y libro de copias

```
fichero (ya en la caché del sistema)
 └ leer un trozo comprimido              pread a un búfer por hilo, o mmap (lo decide la fase 0)
    └ inflarlo con marcas                 u16, en la L2 del grupo
       └ sustituir marcas y leer          una sola pasada; el texto no vuelve a la RAM
          └ órdenes compactas por tesela  lo único grande que se guarda
             └ cobertura y mezcla         tesela a tesela, en la L1
                └ imagen final            3 MB
```

Un motor corriente suele escribir cada byte del contenido varias veces: búfer de lectura, ventana, contenido entero, objetos, listas, aristas y máscara. La regla aquí es que **lo descomprimido no sale de la L2 y a la RAM va, como mucho, un 30 % de su tamaño**. En el abismo calculo ~80 MB de órdenes para 540 MB de texto; en el helipuerto, ninguna: los puntos van directos a la máscara.

Para que no sea un propósito, el motor se compila también con `-DLIBRO`, que cuenta los bytes leídos y escritos por etapa. La puerta de cada ruta compara esa cuenta con la de su ficha.

Tamaños de partida, a confirmar en la fase 6:

| Qué | Cuánto | Por qué |
|---|---|---|
| Tesela | 64×64 px, 4 canales de 16 bits = 32 KB | cabe en la L1 (128 KB) junto a las tablas |
| Trozo comprimido | 256 KB; de 1 a 3 MB ya inflado en `u16` | 3 MB de L2 por hilo, con 4 por grupo |
| Datos que un hilo toca a saltos | ≤ 2,5 MB | es lo que cubre el TLB de primer nivel |
| Trabajo mínimo por tarea | 200-500 µs | diez veces lo que cuesta despertar un hilo, si va bien |
| Contadores y colas de cada hilo | alineados a 128 bytes | la línea de caché es de 128, no de 64 |

## 7. Fases

### Fase 0. Medir tu máquina

Lo ideal es un M1 Pro. Con otro Mac de Apple Silicon el plan vale igual, pero los tiempos se juzgan por el cociente con los rivales. Sin Mac, en Linux se puede llegar a dibujar bien (fases 1 a 5), pero no optimizar.

- [ ] Instala las herramientas de línea de órdenes de Xcode y [elan](https://github.com/leanprover/elan). `cd lean && lake build` tiene que comprobar los ocho ficheros sin errores ni `sorry`.
- [ ] Genera los PDFs: `cd ../pdf-arena && python3 generar.py todos --semilla 777001` (unos 3,5 GB; pide numpy). Usa siempre semillas tuyas.
- [ ] Con el Mac enchufado y sin nada más en marcha: `cd pruebas && ./mide.sh`. Comprueba los teoremas, compila las pruebas, las ejecuta sobre esos PDFs y deja todo en `medidas/`. Si algo sale «DISTINTO», para y arréglalo: la parte de ARM no se ha podido probar.
- [ ] Compila tres rivales y mídelos en tu Mac: GoodhartPDF, KriptaPDF y Teseo. Las recetas están en `compilar()`, en `medir/arena.py`. El cociente con lo publicado convierte los objetivos del apartado 5 a tu máquina. Úsalos solo con los PDFs de la arena: el autor ha anotado fallos de memoria en alguno.
- [ ] Rellena esta tabla en `medidas/maquina.md`:

| Pregunta | De dónde sale | Qué se decide |
|---|---|---|
| ¿A cuántos GHz van los núcleos a los 1, 5, 20 y 60 ms? | `sonda`, rampa | Si a los 5 ms no pasan de 2,5 GHz, las pruebas de menos de 20 ms se dan por buenas al igualar al mejor |
| ¿Cuánto tarda en despertar el último hilo? | `sonda`, dormidos y girando | Cuánto gira un hilo antes de dormirse: el doble del p90, entre 0,1 y 3 ms. Si el p90 pasa de 0,5 ms, dentro de una página no duerme nadie |
| ¿`pread` o `mmap`? | `sonda`, fichero | El más rápido con todos los hilos, y su tamaño de bloque |
| ¿Cuánto cuesta estrenar memoria? | `sonda`, memoria | Si estrenar va a menos de la mitad que reescribir, todo búfer se reutiliza y se toca en paralelo |
| ¿Cuántos flujos a la vez? | `flujos` | El menor número que gane un 5 % o más |
| ¿Qué lector? | `lector` | El más rápido en los cuatro textos |
| ¿Aguantan los prototipos? | `rondas`, `recortes` | Si no ganan en ARM lo que ganaron en x86, se corrigen los objetivos del enigma y de la cebolla |

**Puerta:** `medidas/maquina.md` completo y la tabla del apartado 5 rehecha para tu máquina.

> **Estado (22-12-2026): a medias.** Medido en un Ryzen 7 4800HS con Linux, porque no había un Mac. La tabla del apartado 5 no se puede rehacer para un M1.

### Fase 1. El banco de pruebas

Antes que el motor, porque es lo que permite que Claude Code optimice solo sin estropear nada.

- [x] Actualiza el clon de la arena (`git pull`) y apunta qué ha cambiado. Repítelo al empezar cada fase: las cifras de este plan son las del commit de arriba.
- [x] `banco/arena.sh`: mete tu adaptador en una **copia** del clon y ejecuta `medir`, `referencia`, `conformidad`, `estabilidad` e `interactividad`.
- [ ] `banco/exacto`: un dibujante lento y sencillo (256 muestras por píxel, `double`, un hilo) para versiones pequeñas de cada caso (`generar.py` admite `--lado`, `--rejilla`, `--agujas`, `--vueltas`, `--rondas`, `--niveles`).
- [x] Pruebas metamórficas: el mismo dibujo escrito de otra forma tiene que salir igual. Con 20 semillas de trabajo y **5 reservadas que no se miran hasta la fase 7**.
- [x] Un corpus que no venga de la arena: los PDFs de prueba de [pdf.js](https://github.com/mozilla/pdf.js/tree/master/test/pdfs) y los tuyos. Ahí el motor tiene que dibujar lo mismo que MuPDF.
- [x] `banco/tiempos.py`: alterna versión nueva y vieja, un proceso por toma, 9 tomas o más, y guarda mínimo, mediana, commit, chip y opciones en `medidas/tiempos.jsonl`.

**Puerta:** el banco, con MuPDF tal cual, da lo publicado: 9 de 16, 55 de 56 y 26 de 26.

> **Estado:** `banco/exacto` no se ha hecho: su papel lo hacen `referencia.py` de la arena y las cuentas en Python de `pruebas/rotos.py`. MuPDF tal cual da aquí 8 sesiones de 16 (esta máquina es más lenta y el límite son 5 minutos), 55 de 56 y 27 de 27.

### Fase 2. Adaptador con motor de reserva

- [x] Adaptador en C con el protocolo de `comun.h`. MuPDF compilado por ti: `make build=release HAVE_X11=no HAVE_GLUT=no XCFLAGS="-O3 -mcpu=apple-m1 -flto" libs`.
- [x] Dibujo general en paralelo: una lista de dibujo y bandas de la página repartidas entre hilos.
- [x] Arregla `ocmd` en MuPDF (los grupos de contenido opcional con `/OCMD`).
- [x] Topes de memoria, profundidad y trabajo en todo lo que venga del PDF.

**Puerta:** 9 sesiones de 16 o más, 56 de 56 y 26 de 26, también con ASan y UBSan, y ninguna caída en 1.000 mutaciones. A partir de aquí el motor siempre acaba con un dibujo o un error limpio.

### Fase 3. El taller de Lean

- [x] Junta los dos emisores (`Oclusion.lean` y `Hojas.lean`) en `Emisor.lean`: expresiones enteras y de 64 bits que se demuestran y se imprimen. Que se niegue a emitir algo indefinido en C (desplazar 64 o más, desbordar un entero con signo).
- [x] Emite también las comprobaciones que hoy solo están en el teorema: las nueve igualdades de `Rondas.Enlace`, `Flate.cose`, `Cadena.Local`.
- [x] `genera.sh`: comprueba los teoremas, rechaza cualquier `sorry` o axioma nuevo, emite `gen/` y falla si cambia respecto a lo guardado.
- [ ] Integración continua: Lean y pruebas en Linux; compilar y comparar dibujos en el Mac M1 gratuito de GitHub. **Los tiempos de ahí no valen** (máquina virtual de 3 núcleos).

**Puerta:** en un clon limpio, `./genera.sh && ./prueba.sh` pasa sin tocar nada.

> **Estado:** pasada en local. La integración continua está escrita (`.github/workflows/test.yml`) y no se ha ejecutado: haría falta publicar.

### Fase 4. Los cimientos

- [x] **Hilos.** Un grupo creado antes de abrir el fichero, con clase `USER_INTERACTIVE`. El reparto es un contador atómico, no colas entre etapas: quien acaba coge el siguiente trozo. Giran antes de dormir lo que diga la fase 0.
- [ ] **Memoria.** Un bloque por hilo, reservado una vez y reutilizado entre páginas. Nada de `malloc` en el camino rápido.
- [x] **Inflar por trozos** (`Flate.lean`). Cada hilo busca un comienzo de bloque creíble, infla con marcas de 16 bits y dice en qué bit acaba. La única cadena en serie son las ventanas de 32 KB. Si un trozo no cose, se repite desde el bit bueno. Con marcas se guardan las copias, no lo inflado. Tablas de 12 bits con tablas secundarias; el estado, en variables locales, porque escribir por un `uint8_t *` obliga al compilador a releer todo lo demás.
- [x] **Lector.** El que gane en la fase 0, completado con cadenas, diccionarios, comentarios e imágenes en línea. El corte entre trozos cae en un espacio y se comprueba igual que en Deflate: el estado al acabar tiene que ser el supuesto.
- [x] **Estado por trozos** (`Trozos.lean`): cada trozo entrega su efecto sobre `q`, `Q` y el estado gráfico, y las órdenes que ya puede situar.
- [ ] **Teselas** (`Orden`, `Oclusion`): listas por tesela, de arriba abajo mientras lo de encima tape. Sin las listas, una página de texto va 25 veces más lenta (medido en x86).
- [x] **Páginas corrientes.** Rellenos, trazos, curvas y formularios repetidos guardados ya dibujados: es lo que pide el pergamino.

**Puerta:** el inflado da byte a byte lo mismo que zlib en todos los flujos de la arena y del corpus, y en 100.000 entradas estropeadas no se sale de la memoria. Pergamino en 2 / 10 / 15 ms. Diferencia con `banco/exacto` ≤ 1 nivel de media y ≤ 8 en el p99.

> **Estado:** en vez de teselas, bandas de altura variable y una poda de lo tapado (`medidas/bandas.md`). Queda `malloc` en el lector. El inflado, igual que zlib. El pergamino da aquí unos 4 / 12 / 28 ms: el objetivo es para un M1 y no se ha podido juzgar.

### Fase 5. Las rutas

Una por sesión, en el orden del apartado 8: primero las que estrenan cimientos y más ganan. La puerta es la misma para todas:

1. El teorema compila sin `sorry`, y la ficha dice qué comprueba el C y qué cuesta.
2. Con la condición rota, el dibujo es idéntico al del motor de reserva. Un PDF por cada condición.
3. 20 semillas: dentro de tolerancia frente a `banco/exacto` o a `referencia.py`.
4. ASan, UBSan y TSan, limpios.
5. El tiempo del apartado 5, con `banco/tiempos.py`. En `rondas`, 900 ms: los 280 llegan con la GPU, en la fase 6.
6. El corpus que no es de la arena no cambia.

> **Estado:** hechas `puntos`, `rondas` (sin GPU), `recortes`, `cadena`, `agujas` (exacta, sin estimador), `bucle`, `texturas` (la que aquí se llama `formulario`), `trozos` (cubre `plano`), `imagen`, `reticula`, `mosaico`, `discontinua` y `tinta` (los trazos finos de `plano`, también girados; `Tinta.lean`). El punto 5 no se puede juzgar sin un M1. `Caja.lean` y `Disco.lean`, demostrados sobre enteros (el redondeo del `float`, no). `Guion.lean` da la cota de `discontinua`. `Mosaico.lean`, la de `mosaico`, y `Corrido.lean`, leer el contenido según se descomprime. El punto 2 se cumple con una tolerancia, no con dibujo idéntico: MuPDF suaviza los bordes de otra forma.

### Fase 6. Al límite

Solo con todas las rutas hechas. Un cambio cada vez, y se queda si gana un 2 % o más en dos pruebas sin empeorar ninguna.

- [x] Tamaño de trozo (64 KB a 1 MB), de tesela (32 a 128) y de tablas (11 a 13 bits).
- [ ] Con y sin los núcleos de eficiencia. Despertar el segundo grupo de rendimiento desde el principio.
- [x] `-flto` y optimización guiada por perfil (apartado 9).
- [ ] NEON a mano en los tres bucles que más pesen, mirando el ensamblador.
- [ ] GPU para `rondas`. Primero una prueba en frío que cuente abrir Metal, compilar, calcular y traer los píxeles. Entra si el total baja un 20 % o más.
- [ ] Un bucle NEON demostrado sobre el código máquina con LNSym. No da velocidad: es la prueba de hasta dónde llega la idea.

**Puerta:** la tabla del apartado 5, con lo conseguido al lado y una línea por cada cosa probada, también las que no sirvieron.

> **Estado:** solo lo que no depende de la máquina (`medidas/fase6.md`). NEON, Metal, núcleos de eficiencia y LNSym, sin hacer.

### Fase 7. Endurecer

- [ ] Las 5 semillas reservadas. Estabilidad completa. Un millón de mutaciones con ASan.
- [x] Busca en el código nombres de monstruos, `semilla`, `%ronda` o constantes de `generar.py`: no puede haber ninguno.
- [x] Todas las rutas desactivadas de una en una: el dibujo no cambia más que la tolerancia.

**Puerta:** el banco entero en verde y la Media calculada, ≥ 98 %.

> **Estado (22-12-2026): el 98 % se cumple en este Ryzen; en un M1, sin medir.** Con la arena de ese día y una semilla al azar, Media 98,1 % de mediana (de 98,00 a 98,12): interactividad 0,946, fidelidad 0,959 y lo demás, 1. La metamórfica tiene 1 fallo de 5, explicado y sin cambiar el límite. **El millón de mutaciones no se ha hecho**: se decidió pararlas para publicar. La última tanda, 33.651 con ASan y UBSan (semilla 100), sin caídas ni cuelgues, es de justo antes de `fuentes.patch` y de los pragmas de clang (`medidas/reservadas.md`).

### Fase 8. La propuesta

- [ ] Etiqueta fijada en tu repositorio, adaptador, ficha JSON, receta y párrafo.
- [x] El párrafo cuenta lo que un revisor preguntaría: qué va antes del reloj, qué rutas hay y cuándo se apagan, qué es aproximado, si se usa Metal, de dónde sale cada idea ajena.
- [ ] Firma con tu identidad. Abrir el PR lo decides tú.

> **Estado:** el texto del PR, en `propuesta/README.md`; la ficha, en `adaptador/legio.json`. Publicar lo decide quien firma.

## 8. Las rutas, una a una

### 8.1 `puntos` (helipuerto)

22,5 millones de trazos de longitud cero con remate redondo. Cada punto mide 0,24 px y se solapa con los vecinos.

- **Condición:** opaco, modo Normal, sin máscara ni guiones, mismo grosor y color en la racha.
- **Algoritmo:** sin paths ni aristas. Cada hilo lee su trozo y enciende muestras en una máscara de 64 por píxel. Mismo color: las máscaras se juntan con un OR, en cualquier orden (`Orden.mismo_color`); entre colores, gana el último (`Orden.pinta_eq`). Un píxel lleno no se vuelve a tocar.
- **Ojo:** lo caro es leer. Las líneas son casi iguales: reutilizar la forma de la línea anterior (dónde está cada dígito) ganó aquí 1,6× con gcc y nada con clang. Pruébalo en ARM.
- **La rompen:** un punto semitransparente en medio, otro grosor, remate cuadrado, un `Q` partido entre trozos.

### 8.2 `rondas` (enigma)

100.000 rondas `(x, y) → (y, x + y² + k)` o `(y, x + c·y + k)` módulo p, por píxel.

- **Condición:** la función, ejecutada con símbolos, solo deja polinomios así sobre los dos últimos valores; coeficientes ≥ 0 (en PostScript, `mod` conserva el signo); `/Domain` ≥ 0; p ≤ 5787; las nueve igualdades.
- **Algoritmo:** compilar a `t' = t² + b·u + d` (`rondas_gen.py` lo hace, con cortes donde el paso no existe). Son 5 operaciones float32 por paso. En la CPU, 12 vectores en vuelo y los dos valores turnándose el sitio, sin copiar. En la GPU, 8-16 píxeles por hilo.
- **Ojo en Metal:** `rint` cuesta 4 ciclos en esa GPU, y una suma, 1. Redondea sumando y restando 1,5·2²³, compila sin matemáticas rápidas y comprueba unos puntos contra la CPU antes de fiarte. Mientras Metal compila el kernel, la CPU ya va calculando.
- **La rompen:** un cubo, un módulo variable, p = 5791, una constante no entera, un signo menos.

### 8.3 `plano` (abismo)

1,4 M de rectángulos en un solo path, 1,05 M de polígonos y 1,4 M de rótulos.

- **Condición:** opaco y modo Normal. El trazo de un path es la unión de los trazos de sus partes, así que se puede repartir.
- **Algoritmo:** lo menor que un píxel se suma como área; lo visible, por el camino de teselas. Glifo de menos de un píxel: el área de su contorno en su sitio; si es mayor, su contorno.
- **Precisión:** la página mide 381 km. Coordenadas en `double` hasta restar el origen de la tesela.
- **La rompen:** transparencia, polígonos de distinto color solapados (ahí manda el orden), texto grande.
- **Hecho:** los trazos finos van por `tinta`, con cualquier matriz. Las rondas nuevas giran la página, y eso dejaba fuera el atajo de los rectángulos.

### 8.4 `imagen` (gigapixel)

- **Condición:** 8 bits, RGB o gris, sin máscara ni `/Decode`; con o sin predictor (PNG o TIFF); ejes sin girar; reducción.
- **Algoritmo:** sustituir la marca y sumar en la casilla de destino en la misma pasada, con una tabla de 64 KB por trozo. La imagen descomprimida no se escribe nunca. Filtro de caja exacto con sumas enteras por trozos, que se juntan en los bordes.
- **Lo que sobra de otros:** en la GPU, el inflado dio un tercio que en la CPU; las tablas con parejas de literales no ayudan (medido por Teseo).
- **La rompen:** bloques sin comprimir o de tabla fija, un comienzo de bloque falso, un filtro de fila que no existe.
- **Hecho:** el predictor. Las rondas nuevas mezclan los cinco filtros de fila; cada tramo empieza en la primera fila que no mira la de arriba y se cose con el anterior.
- **Demostrado:** `Caja.lean`, la suma por trozos sin desbordar; `Predictor.lean`, deshacer las filas por tramos.

### 8.5 `recortes` (cebolla)

Hay un prototipo que funciona: `pruebas/recortes.c`, a 0,063 niveles de la respuesta de la arena.

- **Condición:** recortes seguidos que cuelgan uno de otro, círculos o contornos de 64 lados o menos (cóncavos también), y rellenos opacos que cubren la página.
- **Algoritmo:** jerarquía de grupos de 16 y de 256 recortes con un círculo que cabe en todos. De 100.000, solo se evalúan los ~37 que cruzan cada píxel, como semiplanos sobre 64 muestras.
- **Hecho:** el círculo inscrito y el circunscrito salen del path, y no hace falta que sea convexo (`Vueltas.lean`). La mitad de los recortes de la arena nueva son estrellas.
- **Para ir más allá:** cuando todos los recortes que cruzan un píxel tienen la misma normal (la mayoría), el área cortada tiene fórmula y sobran las muestras.
- **La rompen:** un recorte de más de 64 lados, un relleno que no cubre o es translúcido, un `Q` que devuelve un recorte anterior.

### 8.6 `cadena` (infinito)

- **Condición:** la de `Cadena.lean`, más que cada nodo sea del tipo esperado. En un árbol normal, se baja por él.
- **Algoritmo:** la tabla xref es un solo flujo (inflado por trozos); los 2.228 flujos de objetos, una tarea cada uno y sin marcas, porque se inflan enteros. De cada objeto solo interesan `/Kids`, `/Count` y lo heredable. Una tabla de `/Count` a nodo da la página; lo heredado es el último nodo que lo define por encima.
- **La página:** un fractal de 5 niveles y un rótulo en Noto Sans incrustada. Tiene respuesta calculada: el fractal va por `formulario` y el rótulo, por el camino de texto.
- **La rompen:** un `/Count` mal, un ciclo, dos hijos que sean nodos.

### 8.7 `agujas` (ovillo)

Un path de un millón de aristas con todo más fino que un píxel. Unas 200 agujas por píxel.

- **Exacto:** 1.024 columnas por píxel y varias líneas por fila, sumando vueltas. Con 4 líneas, mi cuenta da unos 250 ms.
- **Estimador:** área por píxel y una curva de solape **ajustada por zonas con unos pocos píxeles exactos**, que además dan el error. Si pasa de 3 niveles, se dibuja exacto. No está demostrado: es estadística, y se dice.
- **No hagas:** copiar `1 − exp(−área)` sin más. Es el modelo de la referencia, el autor ya lo señaló en otros motores y puede cambiarla.
- **La rompen:** los cuadros testigo de la propia página, tiras alineadas con los píxeles.

### 8.8 `bucle` (oráculo y firmamento)

10.000 iteraciones escritas una tras otra.

- **Condición:** todos los bloques tienen la misma forma normal. Uno solo distinto y va por el camino general.
- **Algoritmo:** iterar con detección de ciclo por igualdad de bits. En las zonas interiores, un certificado de que la órbita no escapa: un disco que vuelve dentro de sí mismo, con el error de redondeo sumado.
- **No hagas:** rellenar un bloque porque su borde no escapa. El firmamento está hecho para cazar eso.
- **Demostrado:** `Disco.lean`, sobre enteros. El margen de 0,002 px por el `float` está probado, no demostrado.

### 8.9 `reticula` (malla)

- **Condición:** opaco para la primera pasada; el modo Hue y la máscara, al final y por píxel.
- **Algoritmo:** cada hilo infla su parte y pinta en su propia imagen con el número del triángulo; al juntar, gana el mayor (`Orden.pinta_eq`). La misma malla sirve de dibujo y de máscara: se lee una vez.
- **Límite:** es casi todo Huffman. Aquí es donde dos o tres flujos a la vez rinden más: 1,5× medido.

### 8.10 Las pequeñas: `mosaico`, `discontinua` y `formulario` (babel, guiones, fractal)

- **`mosaico`:** el color medio de cada nivel es una combinación lineal del siguiente; se resuelve de abajo arriba, 84 valores en lugar de 2⁴² caminos. Solo por debajo del píxel; por encima, se dibuja. **Por demostrar:** la cota del error al cortar.
- **`discontinua`:** si el periodo es mucho menor que un píxel, alfa = proporción de guion, con error ≤ periodo / (2 × ancho del píxel). Si no, guion a guion: la página lleva bandas testigo que lo comprueban. **Por demostrar:** esa cota.
- **`formulario`:** guardar cada formulario ya dibujado por escala, giro y estado. La clave tiene que incluir todo lo que el dibujo lee. Nada de ampliar texturas pequeñas: hay un testigo para eso. El fractal y las páginas del infinito tienen ahora respuesta calculada: cada nivel, un grupo aislado compuesto con las fórmulas del estándar (ISO 32000, 11.3) y 4 muestras o más por píxel. Los mejores quedan a 0,5-1,5 niveles; MuPDF, en el infinito, a 4,6-8,9.

## 9. Compilación, y qué se puede saltar

```make
CC     = /usr/bin/cc
OPT    = -std=gnu17 -O3 -mcpu=apple-m1 -pthread -DNDEBUG -fvisibility=hidden -flto
EXACTO = -ffp-contract=off -fno-math-errno -fno-trapping-math     # ficheros con aritmética demostrada
APROX  = -ffast-math -fno-finite-math-only                        # solo cobertura y mezcla, nunca los anteriores
ENLACE = -Wl,-dead_strip
```

- **`-mcpu=apple-m1` y no `native`.** Tu Mac puede tener instrucciones que el de la arena no tiene.
- **`-ffast-math`, nunca en todo.** Rompe el redondeo del que dependen `rondas` y los certificados. En los ficheros exactos, cada FMA se escribe a mano.
- **Perfil (PGO).** El formato del perfil cambia con la versión de clang. Guárdalo en texto y conviértelo al compilar; si la conversión falla, se compila sin él.
- **Compilar allí, no traer binarios.** Es lo que hace la arena con los PR, y así MuPDF también va con tus opciones.
- **`restrict`, estado en locales y alineación a 128** en los bucles calientes. Mira el ensamblador de los tres primeros del perfil, no el de todos.
- El clang que trae Lean no sirve para C: no tiene cabeceras. Por eso `CC` lleva la ruta.

| Del sistema | ¿Se puede evitar? | Cómo |
|---|---|---|
| `malloc`, `printf`, `FILE *` | Sí | memoria propia y `write` |
| Copia de `read` | Quizá | `mmap`, si no cuesta más en fallos de página: lo mide la fase 0 |
| Fallos de página | Casi | reutilizar, y tocar en paralelo lo que haga falta estrenar |
| Dormir y despertar hilos | Dentro de una página, sí | girar un rato y tareas grandes |
| Bibliotecas al arrancar | Casi | solo la del sistema; Metal, con `dlopen` cuando haga falta |
| Reparto de núcleos y frecuencia | No | macOS no deja fijar hilos; solo se elige la prioridad |
| El propio sistema | No | la arena lanza un proceso normal de macOS |
| Coprocesador de matrices | No | Apple no documenta sus instrucciones |

Del reto de los mil millones de líneas se aprovecha casi todo: `pread` o `mmap`, trozos con corte en un separador, un acumulador por hilo que se junta al final, cero reservas de memoria y no guardar lo que se puede sumar al vuelo. Lo que cambia es que aquí el texto viene comprimido, y eso cuesta más que leerlo.

## 10. Riesgos

- **El presupuesto puede estar mal.** Sale de ciclos por símbolo medidos por otros en un M5 y de mi x86. Si la fase 0 lo desmiente, manda la fase 0.
- **La arena cambia.** Tres endurecimientos en dos días, y cuatro pruebas de Conformidad y dos respuestas nuevas la misma noche en que se escribió este plan. Una ruta que depende de la forma exacta de un PDF se muere; una que depende de una propiedad comprobada, no.
- **Demostrar por demostrar.** Un teorema que no quita trabajo ni evita un fallo real se descarta.
- **El modelo no es el estándar.** Lean demuestra que el plan equivale al modelo. Que el modelo sea PDF lo dicen las pruebas.
- **Optimizar sin nota.** Con ≥ 98 % de Media, lo que queda son las tablas. Es un buen punto para enseñar lo que hay y decidir si seguir.
