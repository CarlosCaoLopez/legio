# Añade Legio v0.1.0, motor en C con MuPDF de reserva (AGPL-3.0)

Texto del PR. Los cambios: la ficha `medir/contrincantes/legio.json`, la receta en `compilar()`, el párrafo en `TEXTO_LECTORES` y la misma línea en el `README.md`.

Añade [Legio](https://github.com/CarlosCaoLopez/legio) (AGPL-3.0, etiqueta `v0.1.0`), un motor de PDF en C con MuPDF 1.28.7 de reserva. De MuPDF usa también la lectura del
fichero, los objetos y las fuentes. El intérprete, el descompresor en paralelo, el pintado y las rutas rápidas son propios.

### Cómo se compila

`compilar()` clona la etiqueta en `lectores/legio`, ejecuta `terceros/mupdf.sh` (baja MuPDF de mupdf.com, comprueba su SHA-256, le aplica cinco parches y lo compila) y `make`.
Solo hacen falta un compilador de C, `make`, `patch` y `curl`. Con ASan: `ASAN=1 terceros/mupdf.sh .trabajo && make asan`, que deja `legio-asan`.

### Lo que prefiero contar antes de que lo encuentres

- **Enigma:** si una función de tipo 4 es una cadena de rondas de polinomios módulo un entero, se calcula con aritmética vectorial. Se reconoce por su forma algebraica.
- **Guiones:** los que miden mucho menos que un píxel se pintan con su proporción de tinta.
- **Ovillo:** se dibuja contando vueltas, no con el modelo `1 − exp(−área)` de la referencia; por eso queda a entre 5 y 7 niveles de ella. Pasa los tres testigos.
- **Es aproximado:** la cobertura son 16 líneas por fila (4 en rellenos con más de 64 cruces por píxel), y los grupos repetidos se guardan dibujados y se remuestrean.
- Ninguna ruta mira nombres, semillas ni comentarios. Cada una comprueba su condición y, si no se cumple, sigue el camino normal. Se apagan con `MOTOR_SIN`.
- En Lean 4 están demostradas parte de esas condiciones. El resto del C está probado, no demostrado.

### Comprobado antes de abrir el PR

En un Ryzen 7 4800HS con Linux, con la arena en `eb1f389` y la semilla 946261166 (1008 px):

- **16 de 16 sesiones.** Fidelidad 0,959; todos los testigos, bien.
- **Conformidad,** 56 de 56. **Estabilidad,** 29 casos y 150 de 150 del fuzzing, también con ASan y UBSan.
- **Interactividad,** 0,946.
- 33.651 mutaciones propias con ASan y UBSan, sin caídas ni cuelgues, con el binario anterior a los dos últimos retoques.

**No tengo un Mac: no se ha medido en ninguno.** La integración continua del repositorio lo compila y lo prueba en `macos-14`; mira ahí cómo va.

El motor se ha escrito con ayuda de Claude (Claude Code).

---

- [x] Este código es mío, o tengo permiso para aportarlo, y entra bajo la licencia MIT del repo. (Lo añadido aquí; el motor sigue en su repositorio con AGPL-3.0.)
- [x] Si usa código o librerías de otros, digo cuáles y con qué licencia. (MuPDF 1.28.7, AGPL-3.0, con las bibliotecas que trae; `NOTICE` lo detalla.)

🤖 Generated with [Claude Code](https://claude.com/claude-code)
