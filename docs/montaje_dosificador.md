# Dosificador de husillo 28BYJ-48 — montaje

Archivo: `dosificador_husillo.sc` (todo paramétrico). Cotas en el sistema del diseño: eje del husillo = Z, Y hacia arriba, Z = 0 en el inicio del álabe.

## Piezas (PETG, sin soportes)
| STL | Orientación (ya exportada así) | Notas |
|---|---|---|
| dosificador_husillo.stl | Vertical, cubo del motor abajo | Álabe a 45° por debajo y cara plana de empuje arriba. El álabe se prolonga hasta 1 mm de la tapa del motor y acaba en corte recto (sin punta). Unos 69 g macizo. 3-4 perímetros, 30 % de relleno. |
| dosificador_canaleta.stl | Apoyada en el fondo plano, chimenea vertical | Taladros de la tapa en horizontal (Ø15 y 2× Ø4,2): puente corto, sin soporte. |
| dosificador_calzo.stl | Ranura hacia arriba | Se pega bajo la U con cianoacrilato o CA + activador. |
| dosificador_chimenea_botella.stl | Placa de apoyo en la cama, cuello hacia arriba | Desmontable: solo para usar con botella. Se apoya en los rellanos de las aletas con 4 pasadores. |

## Cotas clave
- Husillo Ø42, núcleo Ø14, paso 25, 110 mm de álabe más un cubo de 3 mm. Agujero en D Ø5,1 con planos a 3,1 mm, 9 mm de profundidad (unos 7 mm de eje enganchado).
- U: R interior 22,5 mm (1,5 mm de holgura), pared 2,5 mm, fondo exterior plano 25 mm por debajo del eje. Abierta por arriba en todo el largo, con paredes hasta 21 mm sobre el eje (`h_pared = D_husillo / 2`) y las aletas en V encima. El collar fijo con techo y la chimenea fija ya no existen (features suprimidas: `Chimenea`, `Boca_chimenea`, `Abrir_U_atras`, `Ventana_chimenea`).
- Tapa del motor: Ø15 para el cubo y 2× Ø4,2 a ±17,5 mm, 8 mm por encima del eje.
- **Aletas en V y chimenea desmontable** (15/12/2026):
  - La U va abierta por arriba en todo su largo. Desde el borde de cada pared (`h_pared`) sale una aleta a 45° hacia fuera que llega hasta las paredes del suplemento (`x_aleta` = `ancho_tolva`/2 − `holgura_tolva` = 37,5 mm). Lo que rebosa por encima del husillo resbala de vuelta a la U y no cae a la tolva hasta el final de la canaleta.
  - Arriba de cada aleta hay un rellano plano de 4,5 mm (`apoyo_aleta`) a `y_apoyo` = 31,5 mm sobre el eje, con 2 agujeros Ø3,4 por lado (`D_pasador`) a `z_entrada` ± 23 mm.
  - **Chimenea de la botella** (pieza aparte, `Chimenea_botella`): placa de 3 mm que apoya en los dos rellanos con 4 agujeros a juego, y el tubo de siempre (Ø34, asiento del labio a 51 mm y encaje Ø39 × 11). Se fija con 4 pasadores: tornillos M3 × 10-12 metidos sin apretar, o trozos de varilla de 3 mm. Aguas abajo, el tubo y la placa van abiertos con una rampa a 45° para que no se pellizque ningún trozo.
  - **Sin botella**: se quita la chimenea y se echan las piezas grandes en la V.
- Chimenea: Ø34 interior (boca de la botella Ø33), centrada a 35 mm del inicio del álabe (`z_entrada`). Encaje del cuello Ø39 × 11 mm (rosca de la botella Ø38 × 10 mm medida): el labio de la botella apoya en el escalón Ø34/Ø39. Boca de la botella a 30 mm sobre la punta del álabe (`caida_botella`): borde de la chimenea a 62 mm sobre el eje, 25 mm por debajo del borde del suplemento.
- Descarga: ventana de 32 mm en el fondo desde z 88 hasta el final (lado izquierdo del separador).
- Calzo de 8 mm con una ranura de 5,6 × 4 mm sobre el canto del separador. Separador real a 81,5 mm de la cara exterior de la tapa del motor (z 78-83, parámetro `z_separador`).

## Taladros en la pared corta del suplemento (lado x = +85 de la tolva)
1. Ø10 para el saliente del motor: centrado a lo ancho y a 33 mm del borde inferior del suplemento.
2. 2× Ø4,2 a ±17,5 mm en horizontal y 8 mm por encima del centro del Ø10 (el motor queda con el cuerpo hacia arriba y el cable arriba).
3. `uplemento_tolva_120.sc/.stl` ya los lleva (parámetros `z_motor`, `sep_m4`, `dz_m4`). Si tienes uno impreso sin taladros, usa la tapa de la canaleta como plantilla: apóyala por dentro, centra el Ø15 sobre el Ø10 y marca.

## Montaje
1. Prueba el husillo en el eje: debe entrar a presión suave. Si va flojo, baja `D_eje` a 5,0; si no entra, sube a 5,2.
2. Mete el husillo en la U por el extremo abierto, con el cubo hacia la tapa.
3. Mete la U en el suplemento con la tapa contra la pared, el calzo montado sobre el separador.
4. Motor por fuera: 2 tornillos M4 × 12 que atraviesan oreja + pared + tapa; tuerca por dentro (cabe entre la pared de la U y el álabe, que a ese radio empieza a 12 mm de la tapa).
5. Enchufa el husillo al eje desde dentro antes de apretar del todo.
6. Con botella: pon la chimenea sobre los rellanos de las aletas, mete los 4 pasadores y la botella boca abajo, sin tapón, con la rosca en el encaje. Sin botella: quita la chimenea y echa las piezas en la V.

## Avisos
- Par del 28BYJ-48: unos 0,03 N·m, es decir, unos 1,5 N en la punta del álabe. Un trozo de 10 mm que se cruce entre la punta del álabe y la pared (1,5 mm) lo para.
- El firmware lo mueve a paso completo con dos bobinas, con rampa de arranque y a unos 7 rpm (`DOSIF_US_POR_PASO`), porque por encima de unos 100-250 pasos/s pierde par y se salta pasos. Sin marcha atrás. Se calibra al vuelo con `s dosifus` / `s cebadous`.
- Boca de la Solán de 1,5 L: 33 mm interiores. Con trozos de 10 × 10 el riesgo de bóveda es bajo.
- El husillo va en voladizo y descansa en la U por la punta. Si roza demasiado, se puede añadir un pivote en el extremo.
