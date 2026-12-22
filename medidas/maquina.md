# La máquina de estas medidas

**No es un Mac.** AMD Ryzen 7 4800HS (8 núcleos, 16 hilos, AVX2 y FMA), 15 GB, Ubuntu 24.04, gcc 13.3. El plan pide un M1 Pro. Con esto se
comprueba que el dibujo es correcto y se comparan versiones entre sí; los objetivos en milisegundos del apartado 5, la fase 6 y Metal **no se
han podido validar**. Los datos en bruto están en `entorno.txt`, `sonda.txt`, `pruebas.txt` y `lean.txt`.

| Pregunta | Medido aquí | Qué se decidió |
|---|---|---|
| ¿A cuántos GHz van los núcleos a los 1, 5, 20 y 60 ms? | Un hilo: 0,89 / 1,02 / 2,08 / 2,05. 16 hilos: 1,44 / 1,66 / 1,82 / 1,81 | A los 5 ms no se llega a 2,5 GHz: según el plan, las pruebas de menos de 20 ms se dan por buenas al igualar al mejor |
| ¿Cuánto tarda en despertar el último hilo? | Dormido, p90 de 0,10 a 0,33 ms. Girando, 0,002 ms salvo tras 20 ms parado (0,06) | Los hilos giran antes de dormir. El p90 no pasa de 0,5 ms: pueden dormirse dentro de una página |
| ¿`pread` o `mmap`? | 16 hilos: `mmap` 37,5 GB/s; `pread` de 128 KB, 33,2 | `mmap` |
| ¿Cuánto cuesta estrenar memoria? | Un hilo: 2,2 GB/s la primera vez y 12,1 después | Menos de la mitad: los bloques se reutilizan entre páginas, y los grandes piden páginas de 2 MB (`memoria.md`) |
| ¿Cuántos flujos a la vez? | 2 ganan entre 0,99× y 1,37×; 3 no ganan a 2 | Uno. El plan pedía «el menor que gane un 5 %», que serían 2: **no se ha hecho** en el motor, queda pendiente |
| ¿Qué lector? | Byte a byte, en los cuatro textos | Byte a byte |
| ¿Aguantan los prototipos? | Rondas: 3,22×. Recortes: 587 → 61 ms con 16 hilos | Sí, los dos pasan al motor |

La carga de otros programas del escritorio no se ha podido quitar del todo; por eso se alternan las versiones y se guarda el mínimo además de
la mediana.
