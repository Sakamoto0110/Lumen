# Acervo da Titan

[Índice](INDEX.md) · [GDD final](gdd.md) · [Documento da Titan](<../../WorldDocs/Titan Class Design.md>)

Imagens, plantas e modelos da nave. Em cada pasta, `atual` tem a geração vigente e `historico` tem as anteriores.

As plantas ficam só aqui: o script da nave desenha direto em `blueprints/atual`, ou em `blueprints/proposta` enquanto uma geração espera aprovação. As imagens e os modelos são cópias. O arquivo de trabalho do Blender continua em `assets/titan/source/titan.blend`.

## Atual · geração 2.8

Aprovada em 30/12/2026. Cada lado ganha quatro conjuntos de três hardpoints, cada um em uma turntable, com armas de um, dois ou três hardpoints. Em cima, há radiadores sobre as torretas centrais e perto das duas armas grandes. O resto é igual à [2.7](#geração-27), que ela inclui.

![As armas laterais, do lado esquerdo](images/atual/side_guns.png)

| O quê | Arquivos |
|---|---|
| Plantas | [vista de cima](blueprints/atual/titan-zones.svg) · [cortes](blueprints/atual/titan-decks.svg) · [planta de cada deck](blueprints/atual/titan-deck-plans.svg) · [linhas e nós](blueprints/atual/titan-networks.svg) · [andares, escadas e pressão](blueprints/atual/titan-access.svg) · [munição](blueprints/atual/titan-ammunition.svg) · [acoplador](blueprints/atual/titan-docking-port.svg) · [armas laterais e radiadores](blueprints/atual/titan-side-guns.svg) |
| Armas laterais | [fora](images/atual/side_guns.png) · [recolhidas](images/atual/side_guns_closed.png) · [giradas](images/atual/side_guns_turned.png) · [arma de 3](images/atual/side_set_3.png) · [de 2 e de 1](images/atual/side_set_2_1.png) · [três de 1](images/atual/side_set_1_1_1.png) · [vazias, no começo do jogo](images/atual/start_side.png) |
| Radiadores | [em cima, abertos](images/atual/radiators_top.png) |
| Ponte, aprovada em 30/12/2026 | [1º andar](blueprints/atual/bridge-floor-1.svg) · [2º andar](blueprints/atual/bridge-floor-2.svg) · [3º andar](blueprints/atual/bridge-floor-3.svg) · [corte de lado a lado](blueprints/atual/bridge-section-across.svg) · [corte ao longo da nave](blueprints/atual/bridge-section-along.svg). Desenhadas por `assets/cdc_room/source/draw_plans.py`. As imagens da ponte abaixo e a sala do jogo ainda têm o arranjo antigo. |
| Nave inteira | [fechada](images/atual/ship.png) · [vista explodida](images/atual/ship_open.png) · [com a área da tripulação](images/atual/ship_crew.png) · [no começo do jogo](images/atual/ship_start.png) |
| Arma traseira | [alcance](images/atual/rear_gun.png) · [recolhida](images/atual/rear_gun_closed.png) · [estendida](images/atual/rear_gun_open.png) · [girada](images/atual/rear_gun_turned.png) · [placa no começo do jogo](images/atual/start_rear.png) |
| Canhão de cima | [alcance](images/atual/top_gun.png) · [de perto](images/atual/top_gun_close.png) · [recolhido](images/atual/top_gun_closed.png) · [estendido](images/atual/top_gun_open.png) · [girado](images/atual/top_gun_turned.png) · [placa no começo do jogo](images/atual/start_top.png) |
| Outras armas | [canhão da frente](images/atual/front_gun.png) · [PDC nos quatro estados](images/atual/pdc_states.png) · [PDC e câmeras](images/atual/pdc_camera.png) |
| Linhas e pressão | [linhas na nave inteira](images/atual/networks.png) · [linhas na cidadela](images/atual/networks_citadel.png) · [zonas de pressão](images/atual/pressure.png) · [munição na nave inteira](images/atual/ammo.png) · [munição na cidadela](images/atual/ammo_citadel.png) |
| Tripulação e ponte | [andares da tripulação](images/atual/crew_floors.png) · [níveis separados](images/atual/crew_open.png) · [sala do capitão](images/atual/captain.png) · [janela do capitão sobre a ponte](images/atual/captain_window.png) · [a ponte por dentro](images/atual/cdc_inside.png) |
| Ponte no jogo, 30/12/2026 | [da entrada](images/atual/ponte_entrada.jpg) · [vista geral](images/atual/ponte_visao_geral.jpg) · [primeiro andar](images/atual/ponte_primeiro_andar.jpg) · [navegadora](images/atual/ponte_navegadora.jpg) · [motor da torreta](images/atual/ponte_motor.jpg) · [engenharia](images/atual/ponte_engenharia.jpg) · [anel do capitão](images/atual/ponte_anel_do_capitao.jpg) · [escada dele](images/atual/ponte_escada_do_capitao.jpg) · [console da direita](images/atual/ponte_console_direito.jpg) · [terceiro andar](images/atual/ponte_terceiro_andar.jpg) |
| Sensores e luzes | [sensores, frente](images/atual/sensors.png) · [sensores, trás](images/atual/sensors_back.png) · [luzes, frente](images/atual/lights.png) · [luzes, trás](images/atual/lights_back.png) |
| Carga e atracação | [anéis de carga](images/atual/cargo_ports.png) · [porto na nave](images/atual/docking_port.png) · [acoplador de frente](images/atual/docking_front.png) · [escondido](images/atual/docking_1_hidden.png) · [para estação](images/atual/docking_2_station.png) · [para outra nave](images/atual/docking_3_ship.png) |
| Enviadas pelo autor | [V12, modelo no editor](images/atual/V12-nave-3d.png) · [V13, vista de cima](blueprints/atual/V13-vista-superior.png) |
| Modelos | [nave, Blender](models/atual/titan-gen2.8.blend) · [nave 2.7](models/atual/titan-gen2.7.blend) · [acoplador, GLB](models/atual/docking_coupler.glb). O `titan.blend` de trabalho ainda está na geração 2.5. No objeto `TITAN_GEN2`, `top_gun_extend` e `rear_gun_extend` abrem as armas grandes, `*_traverse` as giram, `pdc_extend` e `pdc_aim` movem os PDCs, e `game_start` mostra a nave do começo do jogo. Na 2.8, `side_extend`, `side_turn`, `side_spin` e `side_loadout` movem e trocam as armas laterais. |

### Propostas da geração 2.8

Os dois desenhos que o autor viu antes de aprovar, em 30/12/2026: [radiadores em cima](blueprints/historico/gen2.8-proposta/titan-radiators.svg) e [a planta 2.8](blueprints/historico/gen2.8-proposta/titan-gen2.8.svg). Na versão final, as armas ganharam alturas diferentes.

## Desenhos do autor

Explicam regras do jogo e não pertencem a uma geração da nave. Ficam em `images/autor`.

| Desenho | O que mostra |
|---|---|
| [Curva de percepção, 1](images/autor/curva-de-percepcao-1.png) | A chance de o alvo perceber o tiro conforme o projétil se aproxima. |
| [Curva de percepção, 2](images/autor/curva-de-percepcao-2.png) | A mesma curva, com o limite da nave em verde. Usada na [seção 4.1 do GDD](gdd.md#41-um-disparo-no-limite-do-alcance). |
| [Bolha do time skip](images/autor/bolha-do-timeskip.png) | Um contato cruza a bolha em volta da nave. O fator do time skip cai até um terço do caminho dele e depois volta a subir. Proposta de 22/12/2026, ainda não decidida. |
| [Região dos sinalizadores](images/autor/regiao-dos-sinalizadores.png) | A faixa dos sinalizadores em relação à Terra, fora de escala. Usada na [base do mundo](<../../WorldDocs/Base do Mundo.md#estações-e-sinalizadores>). |

## Histórico

| Geração | Aprovada em | O que mudou | Plantas | Imagens | Modelo |
|---|---|---|---|---|---|
| [2.7](#geração-27) | 25/12/2026 | Traseira mais alta, arma traseira igual à de cima e cada posição de arma como encaixe. Inclui a 2.6. | 7 | 38 | `models/atual` |
| [2.5](#geração-25) | 18/12/2026 | Casco como blindagem de verdade, com recortes. Inclui a 2.3 e a 2.4. A 2.6 nunca foi aprovada sozinha: entrou junto com a 2.7, e o modelo dela, ainda proposta, ficou em `models/historico/gen2.6`. | 4 | 21 | Sim |
| [2.4](#geração-24) | Junto com a 2.5 | Luzes externas e botão de blackout. | 4 | Não guardadas | Sim |
| [2.3](#geração-23) | 18/12/2026 | Canhão de cima muito maior, sensores passivos e ativos. | 4 | Não guardadas | Sim |
| [2.2](#geração-22) | 18/12/2026 | Células com corredores, oficinas na cidadela, anéis de carga. Inclui a 2.1. | 4 | 7 | Não guardado |
| [2](#geração-2) | 17/12/2026 | Área da tripulação maior e primeiro canhão de cima. | 3 | 7 | Sim |
| [1](#geração-1) | 16/12/2026 | Casco em fuso de 10 km. | 3 | 5 | Sim |
| [Primeiro modelo em 3D](#primeiro-modelo-em-3d) | Feito em 15/12/2026 | Esquemas de 13/12 em blocos, com 6 km. | 1 | 3 | Sim |
| [Esquemas iniciais](#esquemas-iniciais) | 13/12/2026 | Primeiros desenhos, fora de escala. | 2 | | |
| [Estudos](#estudos) | | Comparações feitas entre 15 e 19/12/2026. | | 30 | 6 |

### Primeira sala da ponte no jogo

De 21 a 30/12/2026, com os consoles em balcões, um de frente para o outro.

[Vista do chão](images/historico/sala-1/cdc_room_floor.png) · [da porta](images/historico/sala-1/cdc_room_entry.png) · [o capitão visto do assento](images/historico/sala-1/cdc_room_captain.png) · [a janela vista do anel](images/historico/sala-1/cdc_room_captain_side.png)

### Geração 2.7

Aprovada em 25/12/2026, junto com a 2.6, que ela inclui. A traseira do casco fica uns 40 m mais alta e ganha uma arma traseira igual à de cima, que olha para trás por cima dos drives. Cada posição de arma vira um encaixe, fechado, aberto ou ocupado, para o jogo começar com a nave mais vazia que a desenhada. Da 2.6 vêm os elevadores com escadas em zigue-zague, o distrito da tripulação em andares de 4 m em volta da ponte, as linhas da nave, os nós com os distribuidores de energia locais, a munição redundante como num avião, as câmeras, o canhão de cima como canhão EM que se recolhe numa vala do casco, os PDCs de 8 canos em gimbal, a sala do capitão colada à ponte, a ponte em três andares com o CDC no andar do meio, o vagonete no L3 e as zonas de pressão. Detalhes no [documento da Titan](<../../WorldDocs/Titan Class Design.md#generation-27-the-rear-gun-and-the-slots>).

![Arma traseira aberta, pronta para girar](images/historico/gen2.7/rear_gun_open.png)

- **Plantas:** [vista de cima](blueprints/historico/gen2.7/titan-zones.svg) · [cortes](blueprints/historico/gen2.7/titan-decks.svg) · [planta de cada deck](blueprints/historico/gen2.7/titan-deck-plans.svg) · [linhas e nós](blueprints/historico/gen2.7/titan-networks.svg) · [andares, escadas e pressão](blueprints/historico/gen2.7/titan-access.svg) · [munição](blueprints/historico/gen2.7/titan-ammunition.svg) · [acoplador](blueprints/historico/gen2.7/titan-docking-port.svg)
- **Imagens:** [nave fechada](images/historico/gen2.7/ship.png) · [vista explodida](images/historico/gen2.7/ship_open.png) · [arma traseira](images/historico/gen2.7/rear_gun.png) · demais em `images/historico/gen2.7`
- **Modelo:** [Blender](models/atual/titan-gen2.7.blend)

### Geração 2.5

![Vista de cima da geração 2.5](blueprints/historico/gen2.5/titan-zones.svg)

- **Plantas:** [vista de cima](blueprints/historico/gen2.5/titan-zones.svg) · [cortes](blueprints/historico/gen2.5/titan-decks.svg) · [planta de cada deck](blueprints/historico/gen2.5/titan-deck-plans.svg) · [acoplador](blueprints/historico/gen2.5/titan-docking-port.svg)
- **Imagens:** [nave fechada](images/historico/gen2.5/ship.png) · [vista explodida](images/historico/gen2.5/ship_open.png) · [canhão de cima](images/historico/gen2.5/top_gun.png) · demais em `images/historico/gen2.5`
- **Modelo:** [Blender](models/historico/gen2.5/titan-gen2.5.blend)

### Geração 2.4

![Vista de cima da geração 2.4](blueprints/historico/gen2.4/titan-zones.svg)

- **Plantas:** [vista de cima](blueprints/historico/gen2.4/titan-zones.svg) · [cortes](blueprints/historico/gen2.4/titan-decks.svg) · [planta de cada deck](blueprints/historico/gen2.4/titan-deck-plans.svg) · [acoplador](blueprints/historico/gen2.4/titan-docking-port.svg)
- **Modelo:** [Blender](models/historico/gen2.4/titan-gen2.4.blend)

### Geração 2.3

![Vista de cima da geração 2.3](blueprints/historico/gen2.3/titan-zones.svg)

- **Plantas:** [vista de cima](blueprints/historico/gen2.3/titan-zones.svg) · [cortes](blueprints/historico/gen2.3/titan-decks.svg) · [planta de cada deck](blueprints/historico/gen2.3/titan-deck-plans.svg) · [acoplador](blueprints/historico/gen2.3/titan-docking-port.svg)
- **Modelo:** [Blender](models/historico/gen2.3/titan-gen2.3.blend)

### Geração 2.2

A 2.1 trouxe o porto de atracação e baterias menores. Foi aprovada junto com a 2.2 e não tem desenhos separados.

![Titan da geração 2.2, vista em perspectiva](images/historico/gen2.2/ship.png)

- **Plantas:** [vista de cima](blueprints/historico/gen2.2/titan-zones.svg) · [cortes](blueprints/historico/gen2.2/titan-decks.svg) · [planta de cada deck](blueprints/historico/gen2.2/titan-deck-plans.svg) · [acoplador](blueprints/historico/gen2.2/titan-docking-port.svg)
- **Imagens:** [nave](images/historico/gen2.2/ship.png) · [vista explodida](images/historico/gen2.2/ship_open.png) · [com a área da tripulação](images/historico/gen2.2/ship_crew.png) · [alcance do canhão de cima](images/historico/gen2.2/top_gun.png) · [canhão de perto](images/historico/gen2.2/top_gun_close.png) · [anéis de carga](images/historico/gen2.2/cargo_ports.png) · [porto de atracação](images/historico/gen2.2/docking_port.png)

As outras imagens da 2.2 são iguais às atuais: a área da tripulação, a sala do capitão e o acoplador.

### Geração 2

![Titan da geração 2, vista em perspectiva](images/historico/gen2/ship.png)

- **Plantas:** [vista de cima](blueprints/historico/gen2/titan-zones.svg) · [cortes](blueprints/historico/gen2/titan-decks.svg) · [planta de cada deck](blueprints/historico/gen2/titan-deck-plans.svg)
- **Imagens:** [nave](images/historico/gen2/ship.png) · [vista explodida](images/historico/gen2/ship_open.png) · [com a área da tripulação](images/historico/gen2/ship_crew.png) · [decks da tripulação separados](images/historico/gen2/crew_open.png) · [sala do capitão](images/historico/gen2/captain.png) · [alcance do canhão de cima](images/historico/gen2/top_gun.png) · [canhão de perto](images/historico/gen2/top_gun_close.png)
- **Modelo:** [Blender](models/historico/gen2/titan-gen2.blend)

### Geração 1

![Folha da geração 1, com o casco em fuso](images/historico/gen1/titan_fuso.png)

- **Plantas:** [vista de cima](blueprints/historico/gen1/titan-zones.svg) · [cortes](blueprints/historico/gen1/titan-decks.svg) · [planta de cada deck](blueprints/historico/gen1/titan-deck-plans.svg)
- **Imagens:** [folha completa](images/historico/gen1/titan_fuso.png) · [frente](images/historico/gen1/front.png) · [trás](images/historico/gen1/back.png) · [lado](images/historico/gen1/flank.png) · [cima](images/historico/gen1/top.png)
- **Modelo:** [Blender](models/historico/gen1/titan-gen1.blend)

### Primeiro modelo em 3D

![Primeiro modelo em 3D da Titan, fechado](images/historico/2026-12-15/titan_closed.png)

Feito em 15/12/2026 a partir dos esquemas iniciais, antes do casco em fuso.

- **Planta:** [cortes](blueprints/historico/2026-12-15/titan-decks.svg), já com os pseudo decks de blindagem. A vista de cima é a mesma de 13/12.
- **Imagens:** [fechado](images/historico/2026-12-15/titan_closed.png) · [aberto](images/historico/2026-12-15/titan_open.png) · [corte](images/historico/2026-12-15/titan_section.png)
- **Modelo:** [Blender](models/historico/estudos/titan_class.blend), o mesmo do estudo de tamanhos.

### Esquemas iniciais

[vista de cima](blueprints/historico/2026-12-13/titan-zones.svg) · [cortes](blueprints/historico/2026-12-13/titan-decks.svg)

### Estudos

| Estudo | Imagem | Modelo |
|---|---|---|
| Tamanhos da nave | [ver](images/historico/estudos/titan_sizes.png) | [Blender](models/historico/estudos/titan_class.blend) |
| Três formatos de casco | [ver](images/historico/estudos/titan_topologies.png) | [Blender](models/historico/estudos/titan_topologies.blend) |
| Torreta principal | [ver](images/historico/estudos/titan_turret.png) | [Blender](models/historico/estudos/titan_turret.blend) |
| Armas de trás | [ver](images/historico/estudos/study_rear.png) | [Blender](models/historico/estudos/study_rear.blend) |
| Inclinação da torreta | [ver](images/historico/estudos/study_tilt.png) | [Blender](models/historico/estudos/study_tilt.blend) |
| [Recolhimento das armas](#recolhimento-das-armas) | [ver](images/historico/estudos/study_retract.png) | [Blender](models/historico/estudos/study_retract.blend) |

As folhas acima reúnem cada comparação. Estas são as vistas separadas:

- **Três formatos de casco:** A [perspectiva](images/historico/estudos/titan_topologies/A_persp.png), [lado](images/historico/estudos/titan_topologies/A_flank.png), [cima](images/historico/estudos/titan_topologies/A_top.png) · B, fuso [perspectiva](images/historico/estudos/titan_topologies/B_persp.png), [lado](images/historico/estudos/titan_topologies/B_flank.png), [cima](images/historico/estudos/titan_topologies/B_top.png) · C, espinha [perspectiva](images/historico/estudos/titan_topologies/C_persp.png), [lado](images/historico/estudos/titan_topologies/C_flank.png), [cima](images/historico/estudos/titan_topologies/C_top.png)
- **Torreta principal:** [por fora](images/historico/estudos/titan_turret/outside.png) · [em corte](images/historico/estudos/titan_turret/cut.png)
- **Armas de trás:** A [fechado](images/historico/estudos/study_rear/A_closed.png), [aberto](images/historico/estudos/study_rear/A_open.png) · B [fechado](images/historico/estudos/study_rear/B_closed.png), [aberto](images/historico/estudos/study_rear/B_open.png) · C [fechado](images/historico/estudos/study_rear/C_closed.png), [aberto](images/historico/estudos/study_rear/C_open.png) · D [fechado](images/historico/estudos/study_rear/D_closed.png), [aberto](images/historico/estudos/study_rear/D_open.png)
- **Inclinação da torreta:** [0°](images/historico/estudos/study_tilt/tilt_0.png) · [15°](images/historico/estudos/study_tilt/tilt_15.png) · [25°](images/historico/estudos/study_tilt/tilt_25.png) · [25° na nave, de lado](images/historico/estudos/study_tilt/ship_side.png) · [25° na nave, para a frente](images/historico/estudos/study_tilt/ship_front.png)

O autor aprovou o casco em fuso (B) e a opção D das armas de trás em 16/12/2026.

#### Recolhimento das armas

![Cada arma fora e dentro do casco](images/historico/estudos/study_retract.png)

Feito em 19/12/2026 sobre a geração 2.5, a pedido do autor. Nada está decidido. No Blender, o quadro 0 mostra as armas fora e o quadro 100, recolhidas. As medidas e as propostas estão no [documento da Titan](<../../WorldDocs/Titan Class Design.md#retraction-study>).
