# Dosificador de husillo 28BYJ-48 — montaje

Archivo: `dosificador_husillo.sc` (todo paramétrico). Cotas en el sistema del diseño: eje del husillo = Z, Y hacia arriba, Z = 0 en el inicio del álabe.

## Piezas (PETG, sin soportes)
| STL | Orientación (ya exportada así) | Notas |
|---|---|---|
| dosificador_husillo.stl | Vertical, cubo del motor abajo | Álabe a 45° por debajo y cara plana de empuje arriba. El álabe se prolonga hasta 1 mm de la tapa del motor y acaba en corte recto (sin punta). Unos 69 g macizo. 3-4 perímetros, 30 % de relleno. |
| dosificador_canaleta.stl | Apoyada en el fondo plano, chimenea vertical | Taladros de la tapa en horizontal (Ø15 y 2× Ø4,2): puente corto, sin soporte. |
| dosificador_calzo.stl | Ranura hacia arriba | Se pega bajo la U con cianoacrilato o CA + activador. |

## Cotas clave
- Husillo Ø42, núcleo Ø14, paso 25, 110 mm de álabe más un cubo de 3 mm. Agujero en D Ø5,1 con planos a 3,1 mm, 9 mm de profundidad (unos 7 mm de eje enganchado).
- U: R interior 22,5 mm (1,5 mm de holgura), pared 2,5 mm, fondo exterior plano 25 mm por debajo del eje. Abierta por arriba, con paredes hasta 21 mm sobre el eje (`h_pared = D_husillo / 2`) para que los trozos no salten por encima. Bajo la chimenea hay un collar con techo a 45°, abierto aguas abajo con una ventana en rampa a 45° (`Ventana_chimenea`, `y_ventana`) para que ningún trozo quede pellizcado entre el borde del cuello y el álabe.
- Tapa del motor: Ø15 para el cubo y 2× Ø4,2 a ±17,5 mm, 8 mm por encima del eje.
- Chimenea: Ø34 interior (boca de la botella Ø33), centrada a 35 mm del inicio del álabe (`z_entrada`). Encaje del cuello Ø39 × 11 mm (rosca de la botella Ø38 × 10 mm medida): el labio de la botella apoya en el escalón Ø34/Ø39. Boca de la botella a 30 mm sobre la punta del álabe (`caida_botella`): borde de la chimenea a 62 mm sobre el eje, 25 mm por debajo del borde del suplemento.
- Descarga: ventana de 32 mm en el fondo desde z 88 hasta el final (lado izquierdo del separador).
- Calzo de 8 mm con una ranura de 5,6 × 4 mm sobre el canto del separador. Separador real a 81,5 mm de la cara exterior de la tapa del motor (z 78-83, parámetro `z_separador`).

## Taladros en la pared corta del suplemento (lado x = +85 de la tolva)
1. Ø10 para el saliente del motor: centrado a lo ancho y a 33 mm del borde inferior del suplemento.
2. 2× Ø4,2 a ±17,5 mm en horizontal y 8 mm por encima del centro del Ø10 (el motor queda con el cuerpo hacia arriba y el cable arriba).
3. Plantilla: la propia tapa de la canaleta. Apóyala por dentro, centra el Ø15 sobre el Ø10 y marca.

## Montaje
1. Prueba el husillo en el eje: debe entrar a presión suave. Si va flojo, baja `D_eje` a 5,0; si no entra, sube a 5,2.
2. Mete el husillo en la U por el extremo abierto, con el cubo hacia la tapa.
3. Mete la U en el suplemento con la tapa contra la pared, el calzo montado sobre el separador.
4. Motor por fuera: 2 tornillos M4 × 12 que atraviesan oreja + pared + tapa; tuerca por dentro (cabe entre la pared de la U y el álabe, que a ese radio empieza a 12 mm de la tapa).
5. Enchufa el husillo al eje desde dentro antes de apretar del todo.
6. La botella va boca abajo, sin tapón, con la rosca metida en el encaje y apoyada en el escalón.

## Avisos
- Par del 28BYJ-48: unos 0,03 N·m, es decir, unos 1,5 N en la punta del álabe. Un trozo de 10 mm que se cruce entre la punta del álabe y la pared (1,5 mm) lo para.
- El firmware lo mueve a paso completo con dos bobinas, con rampa de arranque y a unos 7 rpm (`DOSIF_US_POR_PASO`), porque por encima de unos 100-250 pasos/s pierde par y se salta pasos. Sin marcha atrás. Se calibra al vuelo con `s dosifus` / `s cebadous`.
- Boca de la Solán de 1,5 L: 33 mm interiores. Con trozos de 10 × 10 el riesgo de bóveda es bajo.
- El husillo va en voladizo y descansa en la U por la punta. Si roza demasiado, se puede añadir un pivote en el extremo.
