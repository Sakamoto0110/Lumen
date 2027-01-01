# Console do CDC: bancada e botões (teste de integração Pixie)

Bancada de controle do CDC de uma nave de guerra, com slots para botões e três
botões reutilizáveis. Modelado no Blender 5.3 e exportado em glTF 2.0 (GLB).
As unidades são metros e o eixo para cima é o +Y.

## Arquivos

| Arquivo | Conteúdo |
|---|---|
| `cdc_console_bench_4k.glb` (2,8 MB) | Bancada com texturas 4K em WEBP, tangentes, 11 sockets, outlines e 5 botões pré-instalados |
| `cdc_console_bench_2k.glb` (1,6 MB) | A mesma bancada com texturas 2K |
| `button_round.glb`, `button_square.glb`, `button_rect.glb` | Os três botões avulsos |
| `source/CDC_Console_Bench.blend` | Arquivo-fonte, que usa as imagens de `source/textures_4k/` por caminho relativo |
| `source/tools/glb_names.py` | Passo que deve rodar depois de qualquer reexportação (veja a seção "Reexportar") |

A bancada usa um único material, `M_CDC_Console`, com textura PBR combinada
(BaseColor, ORM e Normal). A engine precisa de `scene.environment` para os
metais aparecerem certo.

## Sockets

- **Nomes**: `SLOT_<FORMA>_<PAINEL>_<NN>`, onde a forma é `RND`, `SQR` ou `RECT`
  e o painel é `L`, `C` ou `R`. O nome do nó é só para exibição: procure os
  sockets por `extras.pixie_id`.
- **Extras**:
  - `pixie_role` = `socket`;
  - `pixie_id` é o nome em minúsculas, por exemplo `slot_rnd_l_01`;
  - `button_shape` é `round`, `square` ou `rect`.
- **Origem**: no centro do slot, sobre a superfície do painel inclinado.
- **Eixos locais**:
  - +Y sai do painel;
  - +X aponta para a direita do operador.
- **Transformação**: escala 1. Cada socket é filho do seu `Panel_Control_L/C/R`.
- **Filho `Outline`**: anel branco plano, com o material `Slot_Outline`. Mostre-o
  enquanto o slot estiver vago e esconda-o quando houver um botão instalado.

| Painel | Montados (botão de teste) | Vagos |
|---|---|---|
| Esquerdo | `SLOT_RND_L_01`, `SLOT_SQR_L_01` | `SLOT_RND_L_02`, `SLOT_SQR_L_02`, `SLOT_RECT_L_01` |
| Central | nenhum | `SLOT_RND_C_01`, `SLOT_SQR_C_01`, `SLOT_RECT_C_01` |
| Direito | `SLOT_RND_R_01`, `SLOT_SQR_R_01`, `SLOT_RECT_R_01` | nenhum |

A faixa abaixo das telas fica vazia.

O espaçamento é de 9 mm entre as bordas externas dos outlines, que medem
22, 22 e 60 mm. Por isso os centros ficam a 31 mm entre o redondo e o quadrado,
e a 50 mm entre o quadrado e o retangular. As fileiras ficam a 31 mm uma da outra.

## Botões

- **Hierarquia**: raiz `Base`, que tem `extras.button_shape`, com um único filho,
  `Cap`, que tem `extras.press_travel_m` = 0.003.
- **Botões já instalados na bancada**: a `Base` tem também
  `pixie_role` = `button_preview`.
- **Origem**: a origem da `Base` é o centro da base de montagem, com os mesmos
  eixos do socket. Para instalar, ponha o botão como filho do socket com
  posição e rotação zero e escala 1.
- **Medidas**:
  - planta: Ø19 mm (redondo), 19×19 mm (quadrado), 57×19 mm (retangular);
  - altura total: 11,5 mm;
  - `Base`: de 0 a 6 mm, com flange de 1,2 mm;
  - `Cap`: de 4,5 a 11,5 mm.
- **Aperto**: 3 mm ao longo do −Y local. Com o botão apertado, o fundo da cap
  fica a 1,5 mm, ou seja, 0,3 mm acima da flange.
- **Materiais**: `Button_Base`, `Button_CapSide` e `Button_CapTop`, sem texturas
  e com os mesmos nomes nos quatro arquivos. Cor e rótulo ficam por conta da
  engine.

### UV do rótulo

- **Área**: o material `Button_CapTop` tem uma ilha UV de 0 a 1 que cobre o topo
  inteiro da cap.
- **Direção horizontal**: `u` cresce para a direita do operador, no sentido do +X
  do socket.
- **Direção vertical**: `v = 0` fica na borda de longe, rampa acima. É a origem
  top-left padrão do glTF; no Three.js, use `texture.flipY = false`.
- **Proporção**: o botão retangular usa textura 3:1, por exemplo 384×128.
- **Topo**: os topos vêm em branco.

## Reexportar

No Blender os nomes têm prefixo, como `SLOT_RND_L_01.Outline` e
`button_round.Base`, porque o Blender não aceita dois objetos com o mesmo nome.

1. Exporte em GLB com **Include → Custom Properties** ligado.
2. Rode o script sobre os arquivos exportados:

```
python source/tools/glb_names.py cdc_console_bench_4k.glb button_round.glb button_square.glb button_rect.glb
```

O script renomeia os nós para `Outline`, `Base` e `Cap` e tira uma
propriedade de cena que o addon MCP do Blender põe nos extras.

## Avisos

- O `GLTFLoader` do Three.js renomeia nós com nome repetido (`Outline_1`,
  `Outline_2`, …). Procure o outline pelo socket pai e os sockets por
  `extras.pixie_id`, nunca pelo nome global.
- Testado no Three.js r170: encaixe, aperto e orientação do rótulo conferidos.
  Ainda não foi testado na PixieEngine.

## Bench for the game (English)

`tools/export-cdc.ps1` builds `models/cdc-console-bench.glb` from
`source/CDC_Console_Bench.blend` with `source/tools/build_runtime_bench.py`. The .blend is not
changed. The game version has:

- **24 empty sockets.** The eleven old ones keep their IDs and places. `slot_sqr_weapon_01` to
  `04`, side by side in the middle, are for weapons 1 to 4. The `suggested_use` extra names the
  sockets meant for `external_view`, `acknowledge`, `next_screen` and `blackout`.
- **Three screens:** `Display_Left`, `Display_Center` and `Display_Right`. Each one is its own mesh with
  its own material and UV 0 to 1.
- **Six annunciators,** each with its own mesh and material: `READY`, `WARNING` and `FAULT`, and
  three reserved for sensors, radiators and drive shields. They are dark until the game lights them.

Screens and annunciators follow the sockets: +Y comes out of the panel and +X points to the
operator's right. The three buttons are copied to `models/cdc-button-*.glb`.
