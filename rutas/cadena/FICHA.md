# Ruta `cadena`

Árbol de páginas degenerado en una lista de cientos de miles de niveles.

- **Condición:** Cada nodo tiene una página y, salvo el último, un nodo; `/Count` es 1 más que el del hijo (`Cadena.Local`); ningún `/Count` se repite (`Cadena.Unico`); 1.000 páginas o más; sin cifrar.
- **Lo que cuesta comprobarla:** Inflar y leer todos los flujos de objetos, en paralelo, y una comprobación por nodo sin orden.
- **Teorema:** `Cadena.directo`: con esas condiciones, el nodo de `/Count` = c es el que buscaría la bajada. `Emisor.local_ok` para lo emitido.
- **Emitido y a mano:** Emitido: `gen/cadena.h` (`cadena_local`). A mano: el lector de diccionarios, que ante una forma rara dice que no.
- **Si falla:** Se baja nivel a nivel.
- **PDFs que la rompen** (`python3 pruebas/rotos.py cadena`): dos-nodos, cuenta-mal, al-reves, ciclo.
- **Tiempos:** en `medidas/resultado.md`. Medidos en un Ryzen 7 4800HS con Linux; el objetivo del plan es para un M1 Pro y **no se ha podido comprobar**.
