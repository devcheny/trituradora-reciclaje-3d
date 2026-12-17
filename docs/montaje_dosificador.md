# Dosificador de husillo 28BYJ-48 — montaje

Archivo: `dosificador_husillo.sc` (todo paramétrico). Cotas en el sistema del diseño: eje del husillo = Z, Y hacia arriba, Z = 0 en el inicio del álabe.

## Piezas (PETG, sin soportes)
| STL | Orientación (ya exportada así) | Notas |
|---|---|---|
| dosificador_husillo.stl | Vertical, cubo del motor abajo | Álabe a 45° por debajo y cara plana de empuje arriba. El álabe se prolonga hasta 1 mm de la tapa del motor y acaba en corte recto (sin punta). Unos 69 g macizo. 3-4 perímetros, 30 % de relleno. |
| dosificador_canaleta.stl | Apoyada en el fondo plano, chimenea vertical | Taladros de la tapa en horizontal (Ø15 y 2× Ø4,2): puente corto, sin soporte. |
| dosificador_calzo.stl | Ranura hacia arriba | Se pega bajo la U con cianoacrilato o CA + activador. |
| dosificador_chimenea_botella.stl | Placa de apoyo en la cama, cuello hacia arriba | Desmontable: solo para usar con botella. Se apoya en los rellanos de las aletas con 4 pasadores. |
| dosificador_chimenea_tolva_V.stl | Placa de apoyo en la cama, embudo hacia arriba | Alternativa a la chimenea de la botella: tolva en V del ancho del suplemento con ranura de salida de 20 mm y collarín recto de 10 mm para ampliarla. Mismos 4 pasadores. Unos 65 g. |
| dosificador_brida_vibrador.stl | De canto (ya exportada así) | Brida del motor vibrador, 2 × M3 × 16. |
| dosificador_ampliacion_tolva_V.stl | Orejetas planas abajo, en la cama | Suplemento de 40 mm para la chimenea-tolva en V, con cuna para el motor vibrador. Se apilan los que hagan falta. Unos 48 g. |
| dosificador_tolva_grande_200.stl | Espiga abajo, en la cama, boca hacia arriba | Tolva grande redonda de Ø200 mm (unos 1,6 L) que se encaja encima de la ampliación. Sin soportes. Unos 165 g. |

## Cotas clave
- Husillo Ø42, núcleo Ø14, paso 25, 110 mm de álabe más un cubo de 3 mm. Agujero en D Ø5,1 con planos a 3,1 mm, 9 mm de profundidad (unos 7 mm de eje enganchado).
- U: R interior 22,5 mm (1,5 mm de holgura), pared 2,5 mm, fondo exterior plano 25 mm por debajo del eje. Abierta por arriba en todo el largo, con paredes hasta 21 mm sobre el eje (`h_pared = D_husillo / 2`) y las aletas en V encima. El collar fijo con techo y la chimenea fija ya no existen (features suprimidas: `Chimenea`, `Boca_chimenea`, `Abrir_U_atras`, `Ventana_chimenea`).
- Tapa del motor: Ø15 para el cubo y 2× Ø4,2 a ±17,5 mm, 8 mm por encima del eje.
- **Aletas en V y chimenea desmontable** (15/12/2026):
  - La U va abierta por arriba en todo su largo. Desde el borde de cada pared (`h_pared`) sale una aleta a 45° hacia fuera que llega hasta las paredes del suplemento (`x_aleta` = `ancho_tolva`/2 − `holgura_tolva` = 37,5 mm). Lo que rebosa por encima del husillo resbala de vuelta a la U y no cae a la tolva hasta el final de la canaleta.
  - Arriba de cada aleta hay un rellano plano de 4,5 mm (`apoyo_aleta`) a `y_apoyo` = 31,5 mm sobre el eje, con 2 agujeros Ø3,4 por lado (`D_pasador`) a `z_entrada` ± 23 mm.
  - **Chimenea de la botella** (pieza aparte, `Chimenea_botella`): placa de 3 mm que apoya en los dos rellanos con 4 agujeros a juego, y el tubo de siempre (Ø34, asiento del labio a 51 mm y encaje Ø39 × 11). Se fija con 4 pasadores: tornillos M3 × 10-12 metidos sin apretar, o trozos de varilla de 3 mm. Aguas abajo, el tubo y la placa van abiertos con una rampa a 45° para que no se pellizque ningún trozo.
  - **Sin botella**: se quita la chimenea y se echan las piezas grandes en la V.
  - **Chimenea-tolva en V** (17/12/2026, pieza aparte `Chimenea_tolva_V`, no sustituye a la de la botella): misma placa de 3 mm sobre los rellanos y los mismos 4 agujeros de pasador. De la placa suben dos paredes inclinadas (unos 66° sobre la horizontal, 2,5 mm de pared) desde una ranura de salida de 20 mm (`ancho_boca_tolva`), centrada sobre el husillo, hasta 74 mm de ancho arriba (casi el ancho interior del suplemento, 76 mm), con la boca a ras del borde del suplemento (`y_borde_supl` = 87 mm sobre el eje). Largo 68 mm (z 5 a 73), testeros verticales en los dos extremos. El testero de aguas abajo lleva una ventana del ancho de la ranura con el borde a 45°, como la chimenea de la botella, para que no se pellizquen trozos. Se imprime con la placa en la cama, sin soportes (las paredes se abren 24° respecto a la vertical).
  - Los pasadores quedan debajo de las paredes inclinadas: mételos primero en los rellanos de la canaleta y baja la tolva encima.
  - Ampliable (cambio de Cheny): la boca lleva un collarín recto de 10 mm (pared de 2,5 mm, 74 × 68 mm por fuera) para encajar un suplemento encima. La boca queda 10 mm por encima del borde del suplemento.
  - **Suplemento de la tolva** (`Ampliacion_tolva_V`): tubo recto de 40 mm de alto con la misma sección que el collarín (74 × 68 mm por fuera, pared de 2,5 mm), a tope sobre él. Se fija con 4 tornillos M3 × 8 verticales en 4 orejetas de los lados largos, a x = ±41 y a 19 y 59 mm del extremo del motor. La tolva y cada suplemento llevan arriba orejetas con cartela a 45° (imprimibles sin soporte) y taladro guía de Ø2,6 para que el M3 rosque directamente en el PETG. El suplemento lleva abajo orejetas planas con pasante de Ø3,4. Como arriba lleva las mismas orejetas que la tolva, se pueden apilar varios. Por dentro no queda ningún tornillo ni escalón.
  - **Motor vibrador** (el de las cribas, alojamiento de Ø24,8 como en el soporte de la criba de 1 mm): va en una cuna maciza por fuera del lado largo +x del suplemento, con el eje paralelo a la canaleta y el centro a 21 mm de la pared. La cuna mide 14 mm de largo (2 mm por cada lado de la brida) y lleva un chaflán a 45° en la esquina inferior exterior, que se imprime sin soportes; su borde sube 3 mm por encima del centro, así que el motor entra a presión. Encima va la **brida impresa** (`dosificador_brida_vibrador.stl`, 10 mm de ancho, unos 2 g), que se fija con **2 tornillos M3 × 16** a taladros guía de Ø2,6 y 12 mm de fondo de la cuna, a 33,5 mm entre centros. Deja 0,5 mm de juego sobre la cuna, para que al apretar pise el motor. La brida se imprime de canto, apoyada en una de sus caras planas, sin soportes. La excéntrica sale por un extremo y no toca las orejetas. La cuna queda 10 mm por encima del borde del suplemento de la tolva.
  - **Tolva grande Ø200** (`dosificador_tolva_grande_200.stl`): se pone encima de la última ampliación. Lleva abajo una espiga rectangular de 15 mm (0,3 mm de holgura por lado) que entra en el tubo y queda centrada sobre el borde con un chaflán a 45°. Encima, un cuello recto de 10 mm con el mismo exterior que el tubo y una transición de rectángulo a círculo de 75 mm de alto, con paredes a unos 48° (sin soportes). Arriba, un aro recto de 15 mm y Ø200 exterior. Pared de 2 mm en el cono y en el aro; altura total 115 mm; cabe en la cama de 220. No lleva tornillos, para quitarla y vaciarla rápido; las orejetas M3 de arriba de la ampliación quedan libres.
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

## Reductora planetaria 4:1 (opcional, para más par)
Va entre el motor y la pared del suplemento, en los mismos 2 taladros M4. No hay que reimprimir el husillo: el eje de salida acaba en una D de Ø4,8 con planos a 2,8 (0,2 mm menos que el eje del motor, que ya entraba justo) y se pega en el agujero en D del cubo. El sol lleva la D a Ø5,2 / 3,2 para que entre en el eje del motor sin forzar.

Diseño: `reductora_planetaria_dosificador.sc`. Módulo 1,0, sol de 9 dientes, 3 satélites de 9 y corona interior de 27 (relación 1 + 27/9 = 4:1, mismo sentido de giro que el motor). Ancho de diente 6 mm (corona 6,5), juego 0,15 mm. Satélites en pivotes a 9 mm del eje. Con módulo 0,8 los dientes salían con una sola línea; con 1,0 el diente mide 1,5 mm en el primitivo.

Piezas (STL en `stl/`):
| Pieza | Cantidad | Cara de apoyo |
|---|---|---|
| `reductora_carcasa` (corona + orejas M4) | 1 | cara que toca la pared |
| `reductora_tapa_motor` | 1 | plana |
| `reductora_portasatelites` (con 3 pivotes Ø3) | 1 | disco abajo, pivotes arriba |
| `reductora_eje_salida` | 1 | ya orientada en el STL |
| `reductora_sol` (agujero en D para el eje del motor) | 1 | plana |
| `reductora_satelite_x3` | 3 | plana |

Impresión: PETG, capa de 0,12 a 0,16 mm, 3 perímetros, sin soportes. El sol de 9 dientes deja solo 0,7 mm de pared entre el fondo del diente y el agujero en D: imprímelo al 100 % de relleno y, si no entra suave, pégalo al eje en vez de forzarlo. Si los satélites quedan duros en los pivotes, pasa una broca de 3,4 a mano.

Montaje:
1. Mete el eje de salida en la carcasa desde dentro: la D sale por el agujero central Ø9,6 y el hexágono queda dentro.
2. Encaja el portasatélites en el hexágono, con los pivotes hacia el motor. Pégalo si baila.
3. Pon los 3 satélites en los pivotes y engrasa los dientes (grasa de litio o PTFE).
4. Mete el sol a presión en el eje del motor, a tope contra el resalte. Con el eje de 10 mm, el sol queda entre z 7,5 y 13,5 y la punta del eje queda a 0,5 mm del portasatélites.
5. Tapa sobre el motor (el resalte Ø9 del motor entra en el Ø9,6) y mete el sol entre los satélites girando un poco hasta que engrane.
6. Pega la D de salida en el cubo del husillo (cianoacrilato o epoxi), con el husillo ya dentro de la U.
7. Tornillos: M4 × 30 en lugar de los M4 × 12 (la reductora añade 17 mm), con la tuerca por dentro como antes.

El motor queda 17 mm más hacia fuera. Con 4:1 el husillo gira a 1/4 de velocidad: a 4000 µs por paso son unas 1,8 rpm. Si quieres el mismo caudal que antes, baja `s dosifus` a 2500-3000; el par extra compensa la pérdida a esa velocidad. `DOSIF_SENTIDO` no cambia.
