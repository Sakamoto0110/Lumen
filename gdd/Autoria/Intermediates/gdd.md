# Jogo de escolta espacial — Documento de game design

**Última atualização** · [2026-12-31 · Cinco anos de Lumen](history.md#2026-12-31--cinco-anos-de-lumen) · [Histórico de conciliações](history.md)

Este é o GDD final. Ele é vivo: os agentes o escrevem a partir do que o autor responde no caderno, e qualquer parte pode mudar. O título definitivo do jogo continua em aberto. A visão completa inclui a nave ampliada e a transição para 3D. O autor está migrando a simulação.

Os relatos do autor estão no [caderno](../gdd_wip.md). O mundo está na [base do mundo](<../../WorldDocs/Base do Mundo.md>), e a nave, no [documento da Titan](<../../WorldDocs/Titan Class Design.md>). O [contexto de novembro](contexto.md) reúne o material anterior, reescrito por assunto, e explica os [códigos entre colchetes](contexto.md#de-onde-veio). O que já saiu do jogo, com o motivo e o que ficou no lugar, está em [ideias descartadas](descartadas.md).

## 1. O papel do jogador

Uma corporação de escolta espacial protege pessoas e cargas de alto valor, inclusive em operações ilegais. O jogador assume a chefia do CDC da **Lumen**, uma nave da classe Titan que já está em serviço. O protagonista foi piloto de combate e trabalhou no CDC de uma base em Luna, a lua da Terra, nas torres que atiram da superfície para o espaço. Esta é sua primeira experiência profissional no espaço profundo. [D002, U08, U37–U40]

O capitão recebe os contratos disponíveis e reúne os chefes das estações para discutir rotas. O protagonista participa como um dos chefes. Tem autonomia delegada no CDC, sujeita às condições do contrato. A responsabilidade final continua com o capitão. A rota é do capitão. No meio da viagem, o jogador não influencia a rota. Antes dela, ele pode sugerir, se a sugestão tiver fundamento no que já aconteceu. [D003, U34–U36, U40, O02]

Em público, a corporação é uma empresa limpa. Sozinha, ela é maior do que as maiores rivais somadas, mas parece só um pouco acima da segunda. Foi ela quem fundou a [aliança neutra](<../../WorldDocs/Base do Mundo.md#a-frota-neutra>), para ajudar todos igualmente, e sem nenhuma vantagem escrita no tratado. Por ser enorme, porém, ela age mais rápido com os dados. É assim que sabe tanto sobre cada rival e cada superpotência, enquanto as concorrentes fazem o trabalho pesado. Ela não gosta de mortes desnecessárias, mas sabe que bilhões já morreram por causa das decisões dela, nunca por um ataque. O lucro dela vem de uma frota especializada que trabalha nas sombras, e a Lumen é uma dessas naves. Para quem olha de fora, ela é um cargueiro armado demais ou uma escolta de alto nível. Quando algo grave acontece, a empresa abafa o caso e protege quem é leal, e testa essa lealdade sem avisar. Só o capitão carrega o peso de manter as entregas que ela espera. [As duas caras da empresa](<../../WorldDocs/Base do Mundo.md#as-duas-caras-da-empresa>)

A corporação seleciona pessoalmente capitães capazes de tomar decisões extremas, até mesmo sacrificar a nave escoltada se necessário. O capitão também protege e ampara a tripulação. Mesmo os veteranos se abalam com as consequências. No começo, o protagonista sente esse peso de forma particularmente intensa. [D004, U29–U33, U39]

**Leitura editorial.** A responsabilidade de decidir em condições de incerteza aproxima a rotina do CDC da história da tripulação. O exemplo de duas entregas na mesma lua, na seção 5, mostra essa conexão.

### 1.1. Situação inicial

No [relato de abertura](../gdd_wip.md#2-como-o-jogo-começa), a corporação contrata o protagonista após um contrato que saiu do previsto. As decisões do antigo chefe levaram a um impacto de alta velocidade no CDC. Ele morreu. A comandante dos radares sobreviveu por pouco e ficou com cicatrizes visíveis no rosto. Ela guarda rancor do novo chefe pelo que o anterior fez. [F002, D016–D019, R17–R21]

Foi em Júpiter, no primeiro contrato de verdade depois que a Lumen entrou na frota de elite da empresa. A nave tinha escapado por pouco de uma emboscada e estava sem comunicação. O antigo chefe viu um ponto no radar e atirou, achando que era um pirata. Era a estação de comunicação de uma lua. Ele errou, mas a lua respondeu com um tiro de aviso, que o matou. A nave ficou com danos severos, o contrato foi perdido, e a tripulação foi banida daquela lua para sempre. É o único lugar que começa hostil à Lumen. [O acidente em Júpiter](<../../WorldDocs/Base do Mundo.md#o-acidente-em-júpiter>) [Item 126](../gdd_wip.md#126-o-que-levou-ao-incidente-fatal-do-antecessor) A empresa cobriu os reparos como favor, por causa do histórico da tripulação e da lealdade do capitão. Até pagar, eles recebem só uma fração do lucro. Os contratos do começo são mais leves de propósito, para o novo chefe aprender o equipamento analógico. Só o capitão sabe disso. Na mesma época, Luna foi atacada. O protagonista se feriu lá, dentro da torreta em que combatia, e passou por um tempo de recuperação. Alguém de dentro tinha sabotado a defesa. Ele entrou na lista de suspeitos, foi dispensado sem nenhuma honra e perdeu a carreira. A corporação não teve nada a ver com isso, mas uma nave dela na [frota neutra](<../../WorldDocs/Base do Mundo.md#a-frota-neutra>), que analisa combates, estava ali por acaso. Ela viu que ele era um dos melhores com torretas analógicas, coisa rara em uma época de mísseis, e mexeu os pauzinhos para encaminhá-lo à Lumen enquanto o relatório da batalha ainda era gerado. Sem os pais, com pouco dinheiro e sem carreira, ele não tinha muito para onde ir. O capitão não o escolheu e quase nada sabia sobre ele. [O ataque a Luna](<../../WorldDocs/Base do Mundo.md#o-ataque-a-luna>) [Item 155](../gdd_wip.md#155-como-a-titan-foi-comprada)

A nave é grande e tem muito poder de fogo. O incidente deixou avarias graves. Vários sistemas estão comprometidos e outros começam inoperantes (INOP) à espera de reparos. Os hardpoints dos interceptadores começam vazios. Ainda falta identificar quais sistemas estão disponíveis e como os reparos se relacionam com a progressão. [U37, F002, R22–R23, O14]

### 1.2. Tripulação inicial

O relato de [F002](../gdd_wip.md#2-como-o-jogo-começa) descreve cinco funções. O [contexto de novembro](contexto.md#tripulação) acrescenta o engenheiro e os auxiliares. Em 23/12/2026 entraram três pilotos e uma navegadora, que antes era a Logística 1. A logística ficou com uma pessoa só, a antiga Logística 2. O prefixo SE identifica os fragmentos de novembro. O tamanho da tripulação está em aberto, por decisão do autor. O limite de quinze pessoas, de novembro, não vale mais. A tripulação trata-se como uma família. [SE-F003, SE-F010, SE-F029]

| Papel | Responsabilidade | Relação com a tripulação | Participação na abertura |
|---|---|---|---|
| Capitão | Dá as ordens, escolhe a rota e explica as obrigações e liberdades de cada um. Não pilota. | Amigável, profissional e frio quando necessário. | Recebe o protagonista e valoriza a experiência anterior na base em Luna, mas não gosta de ele ser de lá. |
| Comandante dos radares | Responsável pelos radares do CDC. | Guarda rancor do novo chefe pelo que sofreu com o antecessor. | O protagonista a conhece no CDC. |
| Mecânico | Sistemas mecânicos da nave. | Neutro. | Cuida do motor das torretas, com um deck para cada uma na [ponte](#110-a-ponte-andar-por-andar). [Item 44](../gdd_wip.md#44-responsabilidades-do-engenheiro-e-do-mecânico) |
| Piloto | Controla para onde a nave vai. É o único dos três pilotos que é oficial de comando. | Um dos quatro donos. Conhece o capitão e o engenheiro há décadas. | Ainda não descrita. |
| Outros dois pilotos | Recebem ordens do piloto principal e regulam os sistemas para equilibrar a nave. Pilotar uma nave desse tamanho sozinho é quase impossível, mesmo com tudo digital. | Ficam na ponte, mas não são oficiais de comando. | Ainda não descrita. |
| Navegadora | Escolhe rotas pesando o risco e faz as projeções balísticas avançadas, em que só pôr números no computador não basta. | Animada e entusiasmada, mas extremamente calculista e equilibrada quando precisa. Quer ser a melhor no que faz e provar isso. Finge que está tudo bem, mas [perdeu o sonho dela](#27-o-encontro-com-a-patrulha-da-federação). Foi aluna do capitão, que a vê como uma filha. É uma das quatro donas. | Recebe o protagonista, por ser a mais empolgada, indica o CDC e vai avisar o capitão. |
| Responsável pela logística | Munição, peças, combustível, fluido de resfriamento, comida e suprimentos médicos. É uma pessoa só, porque dividir criaria um conflito em que a logística sempre perde. | Centrada, objetiva e séria. Desconfia da carga, mas prefere não perguntar, por medo de carregar a culpa. | Participa da apresentação no CDC. |
| Engenheiro | Cuida da engenharia geral e participa das decisões sobre energia. | Um dos quatro donos da Titan. | O protagonista o conhece no CDC. |

**Quem manda em quem.** O capitão, os oficiais de comando, os first officers e os terceirizados, nessa ordem. Em geral, todos que têm um cargo nomeado são oficiais de comando, menos os dois pilotos auxiliares. First officers são os auxiliares na ponte, os engenheiros e os mecânicos. A corporação paga os terceirizados. Entre os oficiais da ponte, o protagonista vem logo abaixo do capitão, depois a navegadora, e depois o piloto e a comandante dos radares, no mesmo nível. O que conta é o cargo, e não o tempo com a tripulação. No começo isso gera um pouco de atrito, por três motivos somados: o protagonista é novo a bordo, é visto como “terrestre” e já chega acima dos outros na cadeia de comando. Nas regiões mais externas, Terra e Luna são consideradas uma sociedade só, mesmo sendo de superpotências diferentes. A tripulação, menos o capitão e a navegadora, não gosta muito de terrestres nem de marcianos. Não é pela origem, e sim pelos anos longe dali, em uma realidade totalmente diferente. Parte dela até se formou na [academia da Federação](<../../WorldDocs/Base do Mundo.md#a-academia-da-federação>), por onde passa toda carreira espacial da Terra. [Terrestres, marcianos e o exterior](<../../WorldDocs/Base do Mundo.md#terrestres-marcianos-e-o-exterior>) A navegadora tem, sem ser oficial, autoridade para dar ordens ao protagonista: é próxima do capitão e calcula onde ele vai atirar. [Cadeia de comando](<../../WorldDocs/Base do Mundo.md#cadeia-de-comando>)

O capitão, o piloto, o engenheiro e a navegadora compraram a Titan juntos há cinco anos, em uma noite de comemoração, na véspera de ela ser desmontada. Pagaram 5% do valor original. Era só mais uma nave, e foram eles que a chamaram de Lumen. Antes disso, o capitão foi almirante da Federação. Venceu a primeira batalha sem nenhuma baixa e perdeu a segunda, que o traumatizou. A aluna que o ajudou a se recuperar hoje é a navegadora, e foi por ela que ele largou o posto. Só ela sabe disso e do quanto os contratos são ilegais, porque ele desabafou com ela em uma sala secreta. O resto da tripulação descobre o passado dele durante o jogo, quando uma [patrulha da Federação](#27-o-encontro-com-a-patrulha-da-federação) reconhece a voz do capitão. A história completa está em [De onde veio a tripulação](<../../WorldDocs/Base do Mundo.md#de-onde-veio-a-tripulação>). A corporação paga a manutenção e uma porcentagem dos reparos com uma parte de cada contrato, e o reabastecimento também sai dele. A contratação do protagonista pela corporação é compatível com essa forma de propriedade. [SE-F010, [item 155](../gdd_wip.md#155-como-a-titan-foi-comprada)]

**Leitura editorial.** A navegadora e o chefe do CDC cuidam da mesma coisa por lados diferentes: ela projeta a trajetória, e ele decide e dispara. Isso pode servir para as soluções de tiro no console. O autor ainda não disse como os dois trabalham juntos.

### 1.3. A chegada à Titan

```mermaid
flowchart LR
    Previous["N43 · Antigo chefe do CDC"] -->|"decisões levam a"| Incident["N06 · Contrato anterior: impacto no CDC"]
    Incident -->|"mata"| Previous
    Incident -->|"quase mata e deixa cicatrizes no rosto"| Radar["N07 · Comandante dos radares"]
    Incident -->|"deixa"| Damage["N47 · Avarias graves, sistemas comprometidos e INOP"]
    Radar -->|"guarda rancor por causa do antigo chefe"| Player["N04 · Protagonista, novo chefe do CDC"]
    Captain["N03 · Capitão"] -->|"orienta no começo"| Player
    Logistics["N45 · Navegadora, antes Logística 1"] -->|"orienta no começo"| Player
```

*Relações na abertura, confirmadas pelo autor em F002 e registradas como R18–R22 e R25–R26. O diagrama mostra a situação inicial, e não a ordem das cenas.*

**A chegada.** A Titan está num grande porto perto de uma lua. A navegadora, a mais empolgada a bordo, recebe o novo chefe e indica o caminho para o CDC. A equipe pergunta sobre a experiência dele e apresenta brevemente as particularidades do posto. O capitão o recebe e demonstra que valoriza o trabalho anterior na base em Luna. Por enquanto, deixa de fora os detalhes do incidente que danificou a nave. A ordem exata das apresentações é provisória. [SE-F003 · relato da chegada](contexto.md#a-chegada).

**Uma ideia de abertura, ainda não decidida.** O jogo começa nas lembranças confusas do ataque a Luna. De repente, o protagonista volta à realidade, cara a cara com o capitão, com o contrato e a caneta na mesa para assinar. O autor disse que é só uma das aberturas em que pensou. Ela não substitui a chegada descrita acima. [Item 8](../gdd_wip.md#8-controle-antes-do-cdc)

**O01-C continua em aberto.** A cena é conhecida. O [item 8](../gdd_wip.md#8-controle-antes-do-cdc) adia a escolha de quando e como o jogador assume o controle. O interior é percorrível. No começo, o personagem só anda pelos módulos perto do CDC. O trajeto jogável da chegada está no [item 130](../gdd_wip.md#130-o-que-um-interior-percorrível-exigiria). [SE-F005, F003]

### 1.4. A nave de escolta em 3D

O [relato de 19 de dezembro de 2026](../gdd_wip.md#3-a-nave-em-3d) confirma que a nave precisou crescer e que o jogo passa para 3D. A migração da simulação está em andamento. A premissa do ciclo de jogo continua a mesma. [F003, D024–D027]

O jogador assume o CDC de uma nave que já tem tripulação, uma história recente e avarias. Durante os contratos, a nave recebe melhorias, reparos e reabastecimento. Ao fim de cada contrato, surgem outros e mudam as relações com facções e entre NPCs. O aumento de escala faz parte da revisão do projeto da nave. A progressão durante os contratos continua descrita em F001. [D002, D011–D018, F001–F003]

![Modelo da nave em perspectiva sobre a grade de um editor 3D, com o casco alongado e volumes de várias cores.](images/atual/V12-nave-3d.png)

*V12 — Referência de trabalho enviada pelo autor. A perspectiva mostra o volume da nave no editor, e não a câmera do jogo.*

![Vista superior da nave, com a frente à esquerda, a parte de trás à direita e o CDC indicado na região central.](blueprints/atual/V13-vista-superior.png)

*V13 — Planta da geração 2.5, fornecida pelo autor. A vista reúne vários níveis e identifica o CDC em L3, próximo ao centro da nave. O [acervo](acervo.md) tem as plantas completas e as gerações anteriores.*

A posição do CDC na planta é compatível com a ideia de situá-lo no meio da nave em U13. O CDC não tem janelas, e o exterior só aparece por câmeras externas escolhidas no console. O que a câmera da torreta precisa mostrar está no [item 33](../gdd_wip.md#33-o-que-a-câmera-da-torreta-precisa-mostrar). A transição da simulação para 3D está documentada no [relato F003](../gdd_wip.md#3-a-nave-em-3d).

### 1.5. Decks de comando

A nave de escolta tem função defensiva e mantém um megacanhão na frente. Para a nave ampliada, a [descrição mais recente](../gdd_wip.md#4-decks-de-comando) apresenta **sete decks de comando** como configuração provável. [F004, D028–D029]

| Tipo | Quantidade provável | Localização descrita pelo autor |
|---|---|---|
| Analógico | 5 | Ainda não informada |
| Digital | 2 | “No fundo”, sem posição precisa na planta |

A ideia anterior de U11 era organizar o gameplay em seis decks espelhados, três de cada lado. A divisão acima é a intenção mais recente. O autor ainda não especificou se o espelhamento continua ou como os decks de comando se relacionam com os níveis físicos de V13. O canhão de cima, que o autor também chama de torreta frontal, é o candidato natural ao megacanhão desta nota.

**Leitura editorial, a confirmar.** As armas da Titan somam sete postos: dois na frente, um de cada lado, as duas laterais, o canhão de cima e dois atrás. Isso daria os cinco decks analógicos na frente e no meio, e os dois digitais “no fundo”, com os PDCs e interceptadores que protegem os drives. [O09, R31–R33]

**De onde se controla cada arma.** Decidido em 23/12/2026. [Item 52](../gdd_wip.md#52-o-efeito-de-trocar-de-deck-em-combate)

| Armas | Onde |
|---|---|
| Torretas principais | Um console em cada lado da ponte, ligados pelo trilho que a atravessa. |
| Frente e trás | Trilhos laterais. As telas do console acompanham a cadeira. |
| Canhões de cima | No semiautomático, o jogador delega o disparo a alguém, de qualquer lugar. No manual, ele sobe por uma escada vertical ao terceiro andar da ponte e assume 100% do controle. Lá, cada uma das duas armas tem um console próprio, com dois assentos. Como são hidráulicas, e não elétricas, a sensação é bem diferente. |

**Leitura editorial, a confirmar.** Os lugares que os trilhos ligam também somam sete: as duas laterais, frente e trás de cada lado, e o canhão de cima. São os mesmos sete postos.

Para descrever a experiência no CDC, falta entender o que muda para o jogador entre um deck analógico e um digital. A automação continua sendo o padrão documentado em D005. Ainda não há uma regra que associe um dos tipos de deck ao controle manual ou à automação. [O10, U16–U17, R10]

### 1.6. O que já está decidido sobre a Titan

O [documento da Titan](<../../WorldDocs/Titan Class Design.md>) é a fonte da nave. Este é um resumo do que ele marca como decidido e que afeta o jogador.

- **Papel da nave.** É de uma geração anterior, com uma torreta analógica como arma principal. A classe perdeu espaço na [grande guerra](<../../WorldDocs/Base do Mundo.md#a-grande-guerra>), quando os mísseis venceram os encouraçados. A Lumen foi construída antes dela, mas não lutou na linha de frente. Custa muito menos para reabastecer de munição, se a tripulação souber operá-la. Trabalha no mercado clandestino. [Premissa](<../../WorldDocs/Titan Class Design.md#premise>)
- **O começo não é a nave desenhada.** Os desenhos mostram mais ou menos a nave do meio do jogo. No começo falta muito do arsenal. Os dois canhões de cima ainda não existem, só um painel fechado no lugar de cada um, e os conjuntos laterais estão vazios. Cada torreta central, uma de cada lado, tem só um canhão básico, de um cano. Os canhões da frente já estão instalados. Só alguns PDCs também estão. *Sugestão:* 20 dos 100. O casco é dividido em painéis, em [§4.5](#45-os-painéis-do-casco). [O que é fixo e o que é instalado](<../../WorldDocs/Titan Class Design.md#what-is-fixed-and-what-is-installed>)
- **O alerta de alta G.** Durante um engajamento, a nave avisa que pode haver manobras extremas, e todos fora da ponte precisam estar afivelados. As luzes da nave comunicam isso, e as cores indicam o estado. [Item 78](../gdd_wip.md#78-avisos-por-canais-diferentes)
- **Ponte e CDC.** A ponte é a sala inteira, com três andares. O CDC é o andar do meio dela, com o console das armas. A cadeira do jogador corre em um trilho que atravessa a ponte até o CDC do outro lado, e é assim que ele troca de flanco. Os dois consoles são espelhados: telas e radares idênticos, com botões e controles conforme o que está instalado naquele lado. Trilhos laterais levam às armas da frente e de trás, em [§1.5](#15-decks-de-comando). O lugar de cada posto está em [§1.10](#110-a-ponte-andar-por-andar). [Ponte](<../../WorldDocs/Titan Class Design.md#the-bridge-in-the-game>)
- **Por que o CDC fica no andar do meio.** Para o jogador sentir que está na mesma altura da torreta. É mais fácil controlá-la sabendo que ela está à frente, e não acima ou abaixo. O andar do meio também passa a sensação de estar no meio da nave. É só uma sensação, e não precisa ser exata. Nas plantas aprovadas em 30/12/2026, cada console fica virado para o lado da torreta que controla. Em estudos de controle remoto, o que mais atrapalha é a tela e o comando apontarem para direções diferentes.
- **Do segundo ao terceiro andar da ponte.** Há uma escada vertical em cada um dos quatro cantos, porque ela ocupa pouco espaço e é o caminho mais rápido. Pelos trilhos, a cadeira leva o jogador até perto dela. Em uma emergência, como precisar assumir a arma de trás na mão, ele praticamente se joga na escada, em vez de levantar e correr até a diagonal. As escadas diagonais continuam, ao lado dos anéis. Decidido em 25/12/2026. [Item 52](../gdd_wip.md#52-o-efeito-de-trocar-de-deck-em-combate)
- **Ela nunca pousa.** Uma nave desse tamanho não conseguiria sair do chão. No máximo, fica em órbita, em voo suborbital, ou atraca no [anel de estações de acesso](<../../WorldDocs/Base do Mundo.md#o-anel-de-estações-de-acesso>) que quase toda lua e todo planeta tem. [Premissa](<../../WorldDocs/Titan Class Design.md#premise>)
- **Quem comanda o quê.** O capitão decide a rota, a rotação e as manobras, e um piloto as executa. O CDC tem autoridade total sobre as armas e faz pedidos ao capitão, que pode recusar. [Capitão e manobras](<../../WorldDocs/Titan Class Design.md#the-captain-and-maneuver-requests>)
- **Tipos de trabalho.** Escoltar pessoas, transportar carga, em geral ilegal, e escoltar um supercargueiro ou um [mega cargueiro alugado](#25-os-mega-cargueiros). Os módulos podem mudar entre missões. [Módulos](<../../WorldDocs/Titan Class Design.md#mission-modules>)
- **Armas.** São seis canhões balísticos, sem contar os interceptadores: duas torretas de cada lado, a central e a da frente, e dois canhões em cima, um na frente e um atrás. [Os seis canhões](<../../WorldDocs/Titan Class Design.md#the-six-ballistic-cannons>) As da frente servem para ampliar a cobertura: são mais fracas que a central, e só elas alcançam a frente da nave em médio e longo alcance. Usar uma delas como arma principal exige muito ajuste fino. As laterais sustentam o fogo em lutas longas e crescem muito ao longo do jogo. As de trás são só para defesa e protegem os drives, inclusive a arma grande, igual à de cima. Os dois canhões de cima são os mais fortes, e o golpe único e decisivo é função deles. Baias de torpedos são uma arma secundária, com poucos a bordo, por causa do preço. Nenhum desenho as mostra ainda. [Papel das armas](<../../WorldDocs/Titan Class Design.md#weapon-roles-and-growth>)
- **Munição.** Só a torreta principal tem um ciclo próprio: a munição sai do depósito, passa pelo pré-carregador e só dispara depois de entrar no turntable. No começo, os canhões da frente usam os mesmos tipos de munição da torreta central, e [o barrel decide](#43-montar-a-torreta) quais outros cabem. O canhão de cima usa munição própria. A dos PDCs ocupa quatro depósitos, que uma missão pode trocar por carga. [Munição](<../../WorldDocs/Titan Class Design.md#ammunition>) · [Canhão de cima](<../../WorldDocs/Titan Class Design.md#generation-23-the-great-top-gun-and-the-sensors>)
- **Melhorias.** Cada arma entra em um hardpoint que já existe na nave. O console também começa com encaixes vazios. [Hardpoints](<../../WorldDocs/Titan Class Design.md#hardpoints>) · [Console](<../../WorldDocs/Titan Class Design.md#the-cdc-console>)
- **Armas em triângulo.** Cada lado tem quatro conjuntos de três hardpoints, para tirar o foco do canhão único. Uma arma ocupa um, dois conectados ou três, e um conjunto pode misturar. Cada conjunto gira em uma turntable, e as armas de um e de dois têm também o próprio giro. A de dois fica mais alta, para não bater na de um. A de três sobe e avança para a frente. As torretas em vista são de alto calibre e cadência extrema, para médio alcance. Mísseis teriam lugares próprios, provavelmente só para torpedos. [Geração 2.8](<../../WorldDocs/Titan Class Design.md#generation-28-weapons-in-triangles-and-radiators-on-top>) · [Planta](blueprints/atual/titan-side-guns.svg)
- **Radiadores em cima.** Dois pacotes de aletas sobre cada torreta central e um para cada arma de cima, além dos que já existiam embaixo. Eles se recolhem no casco. [Radiadores](<../../WorldDocs/Titan Class Design.md#radiators-on-top-of-the-hull>)
- **Se esconder.** A Lumen não é uma nave stealth. Ela só usa táticas de stealth. Drive principal desligado, reator no mínimo, todas as armas recolhidas e luzes apagadas. O canhão de cima também se recolhe. Um [estudo em 3D](acervo.md#recolhimento-das-armas) mostra que parte das armas de trás ainda não tem espaço para isso. Os sensores ativos denunciam a nave. Para um stealth mais profundo, o reator pode desligar de vez, com a nave [preparada para religar](#44-quando-o-reator-passa-do-limite). [Energia e calor](<../../WorldDocs/Titan Class Design.md#power-propulsion-and-heat>)
- **Danos.** As linhas têm duas ou três rotas. As torretas principais e o CDC têm reserva local de energia e resfriamento. Em voo, reparo e vedação são automáticos fora da área da tripulação, mas [nem tudo se resolve assim](#19-reparos-e-manutenção). [Redundância](<../../WorldDocs/Titan Class Design.md#redundancy-and-damage>)
- **Hangares.** Quatro, com naves sem tripulação, de drones a destróieres. Pilotos virtuais as controlam do terceiro andar da ponte. [Hangares](<../../WorldDocs/Titan Class Design.md#hangar-complement>)
- **Vida a bordo.** Há um espaço de convivência logo abaixo do CDC, para refeições, conversas e histórias. [Convivência](<../../WorldDocs/Titan Class Design.md#crew-spaces>)

### 1.7. O mundo em volta da Titan

A [base do mundo](<../../WorldDocs/Base do Mundo.md>) é a fonte do universo. Este é um resumo do que já sustenta o jogo.

- **Época e lugar.** O nosso Sistema Solar, entre 2490 e 2550, com 2500 como sugestão. O miolo do jogo fica nos planetas internos e nas luas dos principais gigantes gasosos. Urano e Netuno são a fronteira. Os planetas ficam parados no mapa. [Até onde a humanidade chegou](<../../WorldDocs/Base do Mundo.md#até-onde-a-humanidade-chegou>)
- **Potências.** Cinco superpotências disputam o território, e cada uma tem um ponto de controle que nunca cai: a Federação, o Império, Marte, os jovianos e os planetas externos. [Ceres](<../../WorldDocs/Base do Mundo.md#ceres>) age como mais uma, sem ser reconhecida, e controla todo o contrabando. Os planetas externos são o contrário: mostram tudo o que construíram, ninguém entende como, e o medo do que escondem impede que alguém tente tomar o segredo à força. [As superpotências](<../../WorldDocs/Base do Mundo.md#as-superpotências>) As megapotências são corporações com mais influência que elas, só se interessam por dinheiro e agem nas sombras. A corporação do jogador é uma dessas. [Quem tem poder](<../../WorldDocs/Base do Mundo.md#quem-tem-poder>)
- **Tensão.** A Federação é o alvo número 1 de todos, mas é forte demais para alguém bater de frente. Ela e o Império vivem uma guerra fria, e o Império a vem cercando. [As superpotências](<../../WorldDocs/Base do Mundo.md#as-superpotências>)
- **Naves.** A Federação é a maior exportadora, Marte não exporta nenhuma, e os jovianos quase sempre compram. Há fabricantes clandestinas e estaleiros colossais que quase ninguém sabe que existem. As Raptors vêm de um grupo de corporações que ninguém identifica. As de luxo e turismo são a única categoria que vai de pequena a uns 3 km. Uma nave fora da lei pode ser pirata, mas também roubada. As que lutam de médio a longo alcance preferem mísseis, e os destróieres os combinam com torpedos. As de curto a médio, como os cargueiros armados, preferem canhões automáticos. Canhões balísticos são da Titan e das classes acima dela, e só ela tem canhões que cobrem a nave inteira. Os cruzadores têm no máximo um, dois ou quatro, lentos e com cadência baixa. [Alcance e armas](<../../WorldDocs/Base do Mundo.md#alcance-e-armas>) · [Catálogo de naves](<../../WorldDocs/Catálogo de Naves.md>) · [Quem constrói as naves](<../../WorldDocs/Base do Mundo.md#quem-constrói-as-naves>)
- **Rede.** Estações ao redor do Sol garantem que sempre haja alguma por perto. Sinalizadores abstratos marcam as regiões e levam a comunicação mais longe. [Quem manda em cada região](#23-quem-manda-em-cada-região) depende de influência. [Estações e sinalizadores](<../../WorldDocs/Base do Mundo.md#estações-e-sinalizadores>)
- **Viagem.** Drives de fusão, viagens contadas em ciclos e paradas em estações e grandes portos. Luas e planetas são perigosos, e no começo vale a pena dar a volta. [Lugares e rotas](<../../WorldDocs/Base do Mundo.md#3-lugares-e-rotas>)
- **Corrupção.** Cresce com a distância da Terra. Além de Marte, é severa. [Chegar perto de uma lua](<../../WorldDocs/Base do Mundo.md#chegar-perto-de-uma-lua>)
- **Lei.** As zonas vão dos corredores comerciais, com fiscalização, até a zona preta, onde a patrulha é proibida de entrar. A lei interplanetária não vale em território de corporação. [Potências e leis](<../../WorldDocs/Base do Mundo.md#2-potências-e-leis>)
- **Dinheiro.** Contratos pagam muito bem e custam caro. A corporação recebe a parte dela primeiro. Ela também retém o custo da manutenção, que é pesado mesmo sem combate, e o de uma porcentagem dos reparos, e investe tudo na nave. O resto dos reparos é da tripulação, para que ser imprudente custe caro. Melhorias e trocas de peças são por conta da tripulação. Depois vem o reabastecimento. Os oficiais dividem o pouco que sobra e recebem um valor fixo da corporação. [Exemplo de divisão](<../../WorldDocs/Base do Mundo.md#para-onde-vai-o-dinheiro-de-um-contrato>) No começo do jogo, a tripulação ainda paga os reparos que ela cobriu. [Cargueiros](<../../WorldDocs/Base do Mundo.md#cargueiros>) de 15 a 300 km movem o comércio pesado. [Economia](<../../WorldDocs/Base do Mundo.md#4-economia-e-vida-comum>)
- **Frota neutra.** Superpotências e megacorporações doam naves que vagam pelo espaço, coletam dados e publicam tudo para todos, inclusive as melhores rotas e análises de combate. A mesma aliança faz os mapas e controla os sinalizadores. Atacá-las é declarar guerra a todas as superpotências. As da corporação têm a única permissão do [tratado interplanetário](<../../WorldDocs/Base do Mundo.md#o-tratado-interplanetário>) para usar, em autodefesa, um pulso eletromagnético que queima os computadores de todas as naves em volta. [Frota neutra](<../../WorldDocs/Base do Mundo.md#a-frota-neutra>)
- **Passado.** Quatro pessoas compraram a Titan há cinco anos, depois de uma [longa história juntas](<../../WorldDocs/Base do Mundo.md#de-onde-veio-a-tripulação>). No mundo, o Império e Marte se separaram da Federação. Antes de o capitão servir, Marte e a Federação lutaram por uma década, na primeira guerra interplanetária. Depois, um grupo de pesquisa declarou independência e levou um século para construir uma megaestrutura com material de Júpiter. As colônias jovianas se uniram tarde demais para impedir, mas ficaram independentes entre 2440 e 2470. [Linha do tempo](<../../WorldDocs/Base do Mundo.md#linha-do-tempo-do-mundo>) · [De onde elas vieram](<../../WorldDocs/Base do Mundo.md#de-onde-elas-vieram>) · [História](<../../WorldDocs/Base do Mundo.md#6-história>)

Faltam os lugares da campanha e os nomes das pessoas. Quatro [pontas soltas](<../../WorldDocs/Base do Mundo.md#pontas-soltas>) esperam uma decisão do autor.

### 1.8. O tamanho da nave para o jogador

**Ideia do autor, de 27/12/2026.** [Item 36](../gdd_wip.md#36-notas-livres-e-correções)

- **Sair da citadel.** Durante a progressão normal, o jogador em algum momento precisa deixar a citadel, para fazer um [reparo trivial](#19-reparos-e-manutenção) ali perto, conversar com alguém da tripulação ou atender a outra necessidade.
- **O traje.** Fora da citadel, a pressurização não é obrigatória, e [boa parte da nave fica sem ar](<../../WorldDocs/Titan Class Design.md#generation-26-access-lines-ammunition-and-pressure>) até alguém precisar trabalhar lá. Por isso, alguns trajetos exigem traje espacial, mesmo dentro da própria nave.
- **O propósito.** Essas saídas mostram aos poucos a magnitude da Titan.
- **Um tour opcional.** Em determinado momento, o jogador pode percorrer a nave na escala canônica. No resto do jogo, o espaço é comprimido por conveniência. O tour pode levar horas de uma ponta à outra, e isso é aceitável: ele existe só para mostrar o tamanho verdadeiro. *Conta do agente:* a pé, 10 km em linha reta levam umas duas horas.

### 1.9. Reparos e manutenção

Decidido em 27/12/2026. [Item 53](../gdd_wip.md#53-manutenção-com-as-próprias-mãos-durante-a-viagem)

| Quem repara | O quê | Onde |
|---|---|---|
| Sistemas automáticos | O que dá para resolver em voo | Fora da área da tripulação |
| O jogador, às vezes | Reparos triviais e ajustes de sistemas, raramente algo grave | Sempre muito perto da citadel |
| Uma equipe de manutenção | O que o automático não resolve, conforme o sistema e a gravidade | Com a nave atracada em um porto especializado |

- **Viajar já desgasta a nave.** Só de estar sempre em viagem, ela sofre um desgaste intenso, por fora e por dentro, mesmo sem combate. É por isso que a manutenção precisa ser regular. Em repouso, quase não se desgasta. O que pesa são os drives e as manobras de correção de curso. Elas são leves, e não as manobras agressivas de evasão, mas já bastam para desgastar.
- **O jogador não atravessa a nave à toa.** Por isso os reparos dele ficam tão perto da citadel.
- **Um exemplo.** Cai uma junção de algum sistema que se conecta à citadel. O jogador vai até lá e só a reconecta.
- **São eventos raros.** Servem para dar variedade às atividades, e não podem ser frequentes a ponto de virar uma tarefa chata.
- **Atracou, a equipe olha.** Quase sempre que há uma equipe de manutenção disponível, passar por ela é praticamente obrigatório, até porque a corporação paga.
- **Os drives** são o melhor exemplo: precisam de reparos o tempo todo.
- **Na compra da nave**, há cinco anos, foi diferente. Ela estava tecnicamente operacional, mas exigiu uma rodada de reparos intensos, com gente trabalhando fora da citadel. Não eram reparos de rotina. [Item 36](../gdd_wip.md#36-notas-livres-e-correções)

**Conferido com a física real**

- **As manobras leves.** O autor estimou uns 3 g em certas partes. Na nave desenhada, 3 a 4 g na ponta é o giro a toda força, de [30° em 17 segundos](<../../WorldDocs/Titan Class Design.md#layout-from-front-to-back>). Uma correção leve, como 5° em 30 segundos, dá uns 0,2 g na ponta.
- **Por que elas desgastam mesmo assim.** Com a mesma força g, uma estrutura cem vezes maior sofre cem vezes mais tensão. Para uma nave de 10 km, 0,2 g pesa como 20 g em uma de 100 m com as mesmas proporções. O casco se dobra um pouco para um lado e para o outro, viagem após viagem, e isso cansa o metal.
- **As manobras de evasão.** Cada uma desgasta muito mais do que uma correção leve.
- **Os drives.** Nas reações de fusão mais comuns, os nêutrons deixam o metal das paredes quebradiço. Por isso eles são os que mais precisam de reparo.
- **A velocidade.** A uns 650 km/s, um grão de areia de 1 mg bate com a energia de umas 50 gramas de TNT.
- **Por dentro.** Vibração, calor e pressão gastam bombas, válvulas, vedações e tubulações. Gente a bordo traz umidade e corrosão.

*Sugestão:* o desgaste depender de quanto os drives e as manobras trabalharam e da velocidade, e não dos dias de viagem. Ir rápido custaria mais manutenção, e ficar escondido em repouso não custaria quase nada.

**Leitura editorial.** O que a corporação paga por inteiro é a [manutenção de rotina](<../../WorldDocs/Base do Mundo.md#para-onde-vai-o-dinheiro-de-um-contrato>), como a dos drives. Nos danos de combate, ela continua pagando só uma porcentagem. A necessidade de uma equipe também pesa na [escolha de uma escala](#3-comando-contratos-e-responsabilidade).

**Falta dizer.** Além dos drives, que sistemas precisam de um porto, e a partir de que gravidade. [Item 100](../gdd_wip.md#100-falhas-que-precisam-de-reparo)

### 1.10. A ponte, andar por andar

**Decidido** em 30/12/2026. O autor marcou o lugar de cada posto sobre as plantas e aprovou o conjunto. [Item 52](../gdd_wip.md#52-o-efeito-de-trocar-de-deck-em-combate) · [Plantas aprovadas](<../../WorldDocs/Titan Class Design.md#the-approved-plans-2026-12-30>)

Cada andar tem uma função. O primeiro voa e mantém a nave, o segundo luta e o terceiro tem as mãos direto nas armas e nas naves dos hangares. No meio de tudo fica o mapa.

![Primeiro andar da ponte: a mesa do mapa no centro, os pilotos em volta e os consoles grandes nas paredes.](blueprints/atual/bridge-floor-1.svg)

*Figura. O primeiro andar. A frente da nave fica à esquerda.*

![Segundo andar da ponte: um console de cada lado, o anel de vidro em volta do mapa, a entrada na frente e a sala do capitão atrás.](blueprints/atual/bridge-floor-2.svg)

*Figura. O segundo andar, onde fica o CDC.*

![Terceiro andar da ponte: os globos de tiro, os consoles das duas armas de cima e os pilotos virtuais.](blueprints/atual/bridge-floor-3.svg)

*Figura. O terceiro andar.*

| Andar | Posto | Onde fica e o que faz |
|---|---|---|
| 1º | Pilotos | Os três em volta da mesa, em triângulo, de frente para o mapa. |
| 1º | Logística | Ao lado do mapa. Cuida de munição, peças e combustível. |
| 1º | Motor das torretas | Um deck para cada torreta, embaixo do console dela, com o ajuste mais fino que existe. Tem uma tela só, e o resto são ponteiros, alavancas de passos e chaves. É do mecânico, separado da engenharia geral. |
| 1º | Navegadora | No canto de trás, à direita. O console dobra a quina, com um bloco em cada parede e a tela principal na diagonal. |
| 1º | Comandante dos radares | Um console grande na parede esquerda, do lado oposto ao da navegadora de propósito. |
| 1º | Engenharia geral | O maior console de todos, na parede de trás. É do engenheiro. Tem o disjuntor geral, os disjuntores dos dois barramentos, a verificação dos cinco drives, as temperaturas internas e os fluxos. |
| 1º | Casco e avarias | Na parede da frente. |
| 2º | Protagonista | Um console de cada lado, quase reto, com a cadeira deslizante. |
| 2º | Comunicações | Atrás, ao lado da escada do capitão. |
| 3º | Canhão de cima e arma de trás | Um console para cada, com dois assentos. São maiores, porque tudo neles é mecânico e hidráulico, e incluem os capacitores e a pressão. |
| 3º | Pilotos virtuais | Controlam as naves dos quatro hangares. São 16 lugares, quatro para cada hangar. Quantos estão ocupados depende da partida. |
| 3º | Globos de tiro | Um em cima de cada console. A cadeira sobe até ele. Ainda é um teste. |

- **O mapa.** Uma mesa holográfica no primeiro andar mostra um mapa esférico, que sobe pelo vão e aparece dos três andares.
- **O capitão durante uma operação.** Às vezes ele sai da sala e fica na beirada do mapa, em um anel de vidro no segundo andar. Uma passarela, também de vidro, sai direto da porta dele. Uma escada reta, alinhada com o mapa, desce ao primeiro andar.
- **A cadeira.** Desliza ao longo dos consoles, das armas da frente até as de trás. No meio, ela atravessa a sala por dentro da luz do mapa, ou sobe para o globo. Uma ponte a pé acompanha o trilho.
- **As outras cadeiras.** Cada uma corre em um trilho próprio, ao longo do seu console, por segurança.
- **A entrada.** Fica na frente do segundo andar. Quem chega vê o mapa, um console de cada lado e a janela do capitão no fundo.
- **Quem o jogador vê.** Girando a cadeira, ele enxerga os pilotos dos dois consoles. Do direito, vê a comandante dos radares, e do esquerdo, a navegadora. O contato visual ajuda a comunicação entre os dois.
- **Quem lança as naves dos hangares.** O jogador ou o capitão. As grandes geralmente são do capitão, e nunca de surpresa: o lançamento já costuma estar planejado na missão. [Item 58](../gdd_wip.md#58-o-papel-do-cdc-em-um-lançamento-do-hangar)
- **Emergência.** Trajes e oxigênio ficam em dois lugares opostos, por redundância.
- **Cada departamento tem os próprios consoles,** com controles mais avançados que os do CDC.
- **“Drive” é só o motor da nave.** O que gira a torreta é o motor dela, com a transmissão.

**Sugestão, a confirmar pelo autor**

- **O que fica em cada lugar.** O CDC guarda o que precisa mudar em segundos. Os departamentos ficam com o ajuste fino, antes e depois da luta. A tripulação opera tudo por padrão, e o jogador senta lá quando quiser.
- **Um mapa que não sabe tudo.** Ele mostra só o que o radar já leu, com a idade de cada contato, e tem a cara antiga do resto da nave.
- **O sinal do capitão.** Se ele saiu da sala e foi para a beirada do mapa, a situação é séria.
- **O atraso dos pilotos virtuais.** A 100 mil km, o piloto vê e corrige com uns 0,7 s de atraso. Isso daria um alcance natural às naves dos hangares.
- **Dois assentos, duas tarefas.** Um gira e levanta a arma, e o outro cuida da pressão, dos capacitores e do disparo.

**Em aberto**

- Se a tela principal sobe com a cadeira para o globo.
- A cadeira ainda não anda pelos trilhos da sala, e ninguém sobe as escadas verticais. O resto da ponte já está no jogo, com móveis crus e sem ligação.

## 2. Continuidade entre contratos

O [primeiro fragmento](../gdd_wip.md#1-como-o-jogo-continua) distingue dois momentos. Durante os contratos, a nave recebe melhorias, reparos e reabastecimento. No fim de cada contrato, surgem novas ofertas e mudam relações com facções e entre NPCs. [F001, D011–D014, R11–R16]

**Incerteza expressa pelo autor.** A continuidade está descrita. A existência de um final definitivo permanece incerta, assim como a duração da campanha. [F001, D015]

| Aspecto | O que está definido e o que falta |
|---|---|
| Propósito do jogador | Seguir de um contrato ao outro enquanto a nave e as relações mudam. Ainda não há um objetivo de longo prazo. |
| Regras confirmadas | Ao fim de cada contrato surgem outros, e mudam as relações com facções e entre NPCs. Melhorias, reparos e reabastecimento acontecem durante os contratos. |
| O que entra | O fim de um contrato abre novas ofertas e muda relações. Falta o que mais influencia essas mudanças. |
| O que sai | Novos contratos e relações diferentes. |
| Depende de | Contratos, facções, NPCs e a nave. Falta como a mudança de um afeta o outro. |
| Informação visível | Fora de missão, as ofertas são apresentadas no café da manhã. O modo de comunicar a escolha a quem faltou ainda está aberto. [N23-09, SE-F028] |
| Falhas | Não está definido se fracasso, cancelamento ou interrupção contam como fim de contrato. |
| Exemplo | A nave é consertada durante um contrato. No fim dele, surgem outros e as relações mudam. |
| Estado | Direção confirmada pelo autor. Nada foi verificado no jogo. |
| Em aberto | O01-B: o que determina as novas ofertas. O final do jogo também continua incerto. |

```mermaid
flowchart LR
    Active["N36 · Durante um contrato"] -->|"R11 · acontece"| Work["N41 · Melhorias, reparos e reabastecimento"]
    Active -->|"R12 · depois"| End["N37 · Fim do contrato"]
    End -->|"R13 · surgem"| Offers["N38 · Novos contratos"]
    End -->|"R14 · mudam"| Factions["N39 · Relações com facções"]
    End -->|"R15 · mudam"| NPCs["N40 · Relações entre NPCs"]
```

*Figura 1. O que acontece durante e depois de um contrato, segundo F001. As setas mostram a ordem, e não o que escolhe os contratos ou muda as relações. As relações também podem mudar em outros momentos.*

**O01-B permanece em aberto no [item 23](../gdd_wip.md#23-critérios-para-as-ofertas).** Fora de missão, as novas ofertas são apresentadas no café da manhã. Se o jogador faltar à reunião, um contrato é selecionado automaticamente. O que determina quais opções aparecem, qual opção será escolhida na ausência do jogador e como ele ficará sabendo continuam em aberto. [F001, SE-F028]

### 2.1. Uma jornada a bordo

O ciclo inclui café da manhã, trabalho, lazer, outro período de trabalho e sono. Num período tranquilo, o jogador pode conversar, cuidar de si, conferir provisões e cumprir tarefas. Numa emergência, vai ao CDC investigar. O destino da atividade interrompida segue em aberto no [item 10](../gdd_wip.md#10-uma-rotina-interrompida-por-um-alerta). [SE-F026–SE-F027]

**O café como hábito da tripulação.** O capitão reserva esse momento para que as pessoas conversem sobre seus problemas e as necessidades da nave. Faltar por escolha própria afeta a reputação, sobretudo com o capitão. Essa rotina dá um exemplo concreto do convívio familiar descrito no [item 91](../gdd_wip.md#91-o-que-faz-esta-tripulação-parecer-uma-família). [N23-09, SE-F010]

**Quando a opção de ir ao café desaparece.** Depois de um acontecimento extremo, a opção de aceitar o convite pode ficar indisponível por até dois ciclos. O capitão acaba tentando conversar com o protagonista. Esse limite se aplica à opção, sem definir quanto tempo o personagem leva para se recuperar. O efeito percebido pelo jogador responde ao [item 76](../gdd_wip.md#76-os-efeitos-prolongados-de-um-acontecimento-extremo). O que os outros entendem dessa ausência involuntária permanece aberto no [item 47](../gdd_wip.md#47-a-reação-da-tripulação-à-ausência-involuntária). [N23-10]

### 2.2. A primeira entrega

A corporação avalia a prontidão da Titan em um contrato de transporte de suprimentos de A para B. O [esboço do autor](../gdd_wip.md#5-posição-dos-postos) situa o primeiro posto depois de três ciclos e o segundo depois de mais três. O trecho entre o segundo posto e a entrega em B ainda não tem duração definida. [SE-F010, SE-F024]

**Exemplo de retomada.** Se o jogador sair ao chegar ao posto, retoma com os valores gravados na chegada. Se reabastecer antes de sair, retoma com o combustível reposto. A resposta descreve o que deve persistir. O momento exato da gravação segue em aberto. [Item 6](../gdd_wip.md#6-retomada-do-progresso) · SE-F025.

### 2.3. Quem manda em cada região

O dono de uma região é a facção com mais influência nela. Cada região é marcada por um sinalizador, que é abstrato e neutro. Reprogramá-lo não muda o dono. [Item 115](../gdd_wip.md#115-onde-a-jurisdição-é-disputada)

**No começo do jogo, só há tensão.** Uma seed define o ponto de partida, inclusive se duas facções de uma região são inimigas. [Item 149](../gdd_wip.md#149-guerra-paz-ou-tensão)

**Alguns lugares nunca mudam de dono.** São os pontos de controle das [cinco superpotências](<../../WorldDocs/Base do Mundo.md#as-superpotências>): Terra, Luna, Marte, Ganimedes e a estação dos planetas externos.

A influência muda aos poucos, com reputação e fama. Quando a facção no controle perde espaço, o que acontece depende da relação dela com a segunda mais influente:

| Relação entre as duas | O que acontece | O que sobra para quem perde |
|---|---|---|
| Inimigas de 1º grau | **Guerra.** Outras superpotências entram, provavelmente por interesse comercial, e a região fica em guerra por um tempo. No fim, ela fica com a terceira mais influente. | A facção anterior cai para o último lugar de uma vez, alguns pontos percentuais abaixo da última. Reconquistar é possível só em teoria. |
| Inimigas de 2º grau: rivais, com alguns interesses em comum | **Guerra civil.** O mapa da região se fragmenta, como um ruído que se espalha. | Cai para o segundo lugar. |
| Rivais menores ou aliadas | **Troca sem guerra.** A região fica neutra, e a segunda assume o controle. | Não foi descrito. |

```mermaid
flowchart LR
    I["A facção no controle perde influência"] --> R{"Relação com a segunda mais influente"}
    R -->|"inimiga de 1º grau"| W["Guerra"]
    R -->|"inimiga de 2º grau"| C["Guerra civil"]
    R -->|"rival menor ou aliada"| N["A segunda assume sem guerra"]
    W --> T{"Há uma terceira facção?"}
    T -->|"sim"| WZ["A terceira fica com a região, e a anterior cai para último"]
    T -->|"não"| W2["50% para cada lado. Quem perde é expulsa para o sinalizador mais próximo"]
    C --> CZ["Quem perde cai para segundo"]
```

*Figura 5. Como uma região muda de dono.*

**A guerra civil.** Sem o jogador, a chance é de 50% para cada lado. Os dois ficam equilibrados por um tempo. Depois o equilíbrio se quebra, e um deles cresce cada vez mais rápido. O jogador pode interferir no resultado.

*Leitura editorial:* essa é a forma de uma curva logística, `crescimento = s · x · (1 − x)`. `x` é a parte da região que um lado controla, e `s` é a vantagem dele. Enquanto `s` é zero, os dois se equilibram. Depois de um tempo, um sorteio decide para que lado `s` vai. As ações do jogador poderiam empurrar `s`.

**Quem ganha com a guerra.** Sem o jogador, a terceira mais influente passa para primeiro, e a segunda continua em segundo. A segunda gastou tanto na guerra que não tem recursos para recuperar e administrar a região. Ela também não perde influência. Para isso, seria preciso simular a guerra de verdade, o que pode entrar no escopo no futuro, mas não agora.

**Regiões com só duas facções.** Ficam quase sempre longe do miolo. Se as duas nascem inimigas de 1º grau, a região provavelmente já começa em guerra, com 50% de chance para cada lado. Quem perde é expulsa, vai para o sinalizador mais próximo e começa a atuar lá. Nas regiões externas, o jogador não chega a tempo de interferir. Se acontecer perto de Marte, por exemplo, dá tempo de pesar no resultado sem perceber.

**O jogador na guerra.** Ele pode virar o resultado, mesmo sem querer e sem nem saber que a guerra começou. Um contrato comum já pode pesar para um dos lados. Por exemplo, a Titan escolta um arsenal militar, e a guerra em que ele será usado só começa depois da partida. Ninguém a bordo tinha como saber.

*Leitura editorial:* se toda a influência que a dona perde for para a terceira, a conta sempre fecha. Com uma diferença de 3 pontos:

| Facção | Antes da guerra | Depois |
|---|---|---|
| Dona da região | 40% | 7% |
| Segunda | 35% | 35% |
| Terceira | 15% | 48% |
| Última | 10% | 10% |

Isso dá à terceira um motivo para provocar a guerra entre as duas primeiras, e esse trabalho pode virar contrato. Falta dizer quem pode vencer quando o jogador interfere.

**Quem leva a culpa.** A facção que perde só fica sabendo qual é a superpotência com quem a Titan tem mais vínculo. Em teoria, isso traz mais ataques diretos, mas contra a superpotência inteira, e não só contra o jogador. O autor ainda não fechou essa parte. Até lá, o inimigo não precisa saber que a Titan participou. [Item 64](../gdd_wip.md#64-como-os-resultados-afetam-a-relação-com-as-facções)

**Quando o sinalizador apaga.** Acontece por pouco tempo, quase sempre na troca de regime. O mapa deixa a região cinza na hora, e o sinalizador volta em minutos ou em até uma ou duas horas de jogo. Enquanto isso, não dá para mandar nem um pedido de socorro. O comércio não muda de rota por causa disso: o autor aceita pequenas alterações, mas não quer recalcular uma região inteira. [Item 68](../gdd_wip.md#68-o-que-os-sinalizadores-fazem-e-quem-os-mantém)

Falta definir quanta influência cada ação rende.

### 2.4. Como a informação chega

O que se sabe depende de onde se olha e de quando. O rádio, o mapa e as conversas em portos e postos podem contar coisas diferentes, e isso é de propósito. [Item 112](../gdd_wip.md#112-o-quanto-uma-carta-de-rotas-está-atualizada)

| Fonte | O que conta | Limite |
|---|---|---|
| Rádio | Serve de distração e às vezes cita uma guerra ou uma mudança de dono. | Só quem estiver ouvindo fica sabendo. |
| Capitão | Avisa que a nave está entrando em uma região de guerra e manda liberar todas as armas e esperar ataques surpresa. | Normalmente só quando tem vínculos, bons ou ruins, com as principais facções da guerra. |
| Mapa | Mostra as regiões, quem as controla e os principais postos. | Atrasa algumas horas de jogo. Só o sinalizador apagado aparece na hora. |
| Painel de notícias | Território, economia e oportunidades. Às vezes, uma [desculpa esfarrapada](<../../WorldDocs/Base do Mundo.md#as-duas-caras-da-empresa>) da corporação para o que a Lumen fez. | Quase sempre é só decoração. As desculpas não aparecem depois de toda missão. |
| Tripulantes e outros NPCs | Comentam que uma região mudou de dono. | Depende da pessoa e da sorte. |

**Como o mapa se atualiza.** A notícia chega à [aliança neutra](<../../WorldDocs/Base do Mundo.md#a-frota-neutra>), que corrige o mapa e o espalha pelos sinalizadores. É ela que cuida dos sinalizadores.

**Região de guerra.** É muito mais perigosa. O jogador nem sempre recebe um aviso antes de entrar.

**O silêncio do capitão.** Também é informação, mas não é prova. Ele pode estar escondendo algo ou pode só não saber. Às vezes, a tripulação descobre em um porto, no meio da missão, que a região entrou em guerra há pouco tempo.

**Quando a notícia chega no meio da missão.** O capitão pode mudar um pouco a rota para evitar o conflito, para se defender ou até para atacar. O que muda é o estado da nave:

```mermaid
flowchart LR
    N["A tripulação descobre a guerra"] --> S{"Como está a nave?"}
    S -->|"ainda fraca"| E["O capitão desvia e evita o conflito"]
    S -->|"mais forte"| R["Reunião para avaliar a nave"]
    R -->|"vale o risco"| C["Caminho mais curto, com risco de combate"]
    R -->|"não vale"| E
```

*Figura 6. Como a tripulação decide o caminho quando descobre uma guerra. Fonte: [item 112](../gdd_wip.md#112-o-quanto-uma-carta-de-rotas-está-atualizada).*

Nessa fase, todo combate faz a nave levar tiros. Cada dano é mínimo, mas eles se acumulam. Por isso a conta não é só se dá para vencer, e sim se a nave aguenta mais uma luta antes do próximo reparo.

**Depois da guerra.** O jogador descobre de forma indireta. Um tripulante pode brincar: será que fomos nós que causamos isso? Besteira, seria impossível. Às vezes, foram eles mesmos.

*Leitura editorial:* o atraso de algumas horas combina com distâncias reais. Ir de Urano até a Terra e voltar leva quase seis horas na velocidade da luz. Já a região cinza conta na hora que algo mudou, mas não quem ganhou. Entre uma notícia e outra, o jogador decide sem saber quem manda ali.

### 2.5. Os mega cargueiros

São naves de 100 a 300 km dos [planetas externos](<../../WorldDocs/Base do Mundo.md#planetas-externos>), quase sem armas e muito blindadas. Os supercargueiros, de 15 a 45 km, são outra classe, com motor comum. [Todos os tipos](<../../WorldDocs/Base do Mundo.md#cargueiros>) · [Item 113](../gdd_wip.md#113-o-que-um-corredor-de-carga-conecta)

**Os alugados.** Uma indústria aluga um para levar materiais preciosos e pede escolta. A carga vale 100 mil vezes o preço da escolta. A bordo vai uma equipe de segurança dos planetas externos, que protege o segredo do drive, e não a nave. A Titan escolta só o trecho perigoso, porque essas naves são lentas demais para acompanhar o caminho inteiro. Que trecho é esse está [em revisão](#26-o-risco-de-um-trecho).

**Os que funcionam como hub.** O destino deles é uma região, e não um porto. Cada um tem uma rota fixa, porque precisa reabastecer no caminho. Ele fica um tempo em uma região, troca material bruto por processado, ou o contrário, e segue para a próxima. O jogador pode ir até ele e comprar em lote. Raramente alguém os ataca. A blindagem é extrema, e roubar uma carga desse tamanho seria um pesadelo logístico. O resto desta seção fala só deles.

**O mapa avisa.** Ele mostra onde cada hub está e a data de partida.

**A viagem é um truque.** Essas naves são lentas demais, mesmo com os drives avançados. Na história, elas nunca param. No jogo, elas passam de uma parada para a outra sem fazer o caminho. É uma escolha de conveniência e otimização: uma nave tão grande e quase parada poderia causar falhas no radar.

| Quando | Na parada atual | Na próxima parada |
|---|---|---|
| Até a véspera da partida | A nave está aqui. | Nada. |
| Um dia antes da partida | A nave continua aqui. | Surge uma cópia. |
| Na data de partida | A cópia antiga é apagada. | A cópia passa a ser a nave. |

O jogador não consegue estar nos dois lugares ao mesmo tempo, então nunca vê as duas. Quem chega cedo à próxima parada já encontra a nave lá.

*Leitura editorial, para o truque não falhar:*

- **Distância entre paradas.** Em um dia, freando na segunda metade, uma nave cobre 5,5 milhões de km a 0,3 g e 18 milhões a 1 g. Paradas mais distantes que isso impedem que alguém veja as duas cópias. Entre planetas, sempre há folga: Marte nunca fica a menos de 55 milhões de km da Terra.
- **Quem está perto na hora da partida.** A cópia cobre quem chega ao destino, mas não quem ficou na origem. Basta adiar a exclusão até a nave antiga sair do radar do jogador. Ela pode continuar parada, porque quase não se move mesmo.
- **Uma nave só.** Estoque e danos precisam valer para as duas cópias durante esse dia.

### 2.6. O risco de um trecho

> **Rascunho, em revisão desde 19/12/2026.** O autor achou a própria mensagem confusa e vai revisar. Nada desta seção está decidido, e nenhuma outra parte do GDD depende dela. [A mensagem original](../gdd_wip.md#60-informações-sobre-a-carga-antes-da-partida)

A saída e a chegada já são perigosas. Uma região em guerra é o topo: o risco dela é o da saída e da chegada elevado ao cubo. As zonas negra e preta ficam fora da escala, porque não são rotas comuns. Em uma região em guerra há mais inimigos e mais contatos ambíguos no radar, e até um aliado pode tratar a Titan como inimiga, por achar que ela está disfarçada.

| Nível | Situação | Risco | Se `x` for 3 | De onde vem |
|---|---|---|---|---|
| 1 | Meio da rota, em região calma | 1 | 1 | Sugestão |
| 2 | Saída e chegada | `x` | 3 | Autor |
| 3 | Região em guerra civil | `x²` | 9 | Sugestão |
| 4 | Região em guerra | `x³` | 27 | Autor |

O valor de `x` precisa de teste. O risco é volátil: uma região pode mudar de nível no meio da missão.

**A tripulação não vê a escala.** Ela só consegue uma ideia vaga, juntando pistas:

| Pista | O que ajuda a descobrir |
|---|---|
| Quem está por trás do cargueiro | Que inimigos vêm junto com o cliente. |
| De onde ele vem e para onde vai | As relações entre os donos das regiões. |
| Quanto ele paga, comparado ao valor da mercadoria | Se o cliente está pagando por um perigo que não contou. |
| Quem controla a região de destino, e qual superpotência | Preenche as lacunas. |
| Dados pedidos à corporação | Ajudam quando está difícil planejar. |

*Leitura editorial:*

- **O preço como alerta.** Em uma carga preciosa, o valor normal é 100 mil vezes o da escolta. `alerta = 100.000 × pagamento ÷ valor da carga`. Uma carga de 100 milhões paga 1.000 pela escolta, e o alerta é 1. Se o cliente oferecer 10.000, o alerta é 10, e ele sabe de algo. Um alerta de 1 não garante nada, porque o cliente pode mentir ou também não saber.
- **A corporação tem interesse próprio.** O que ela deixa de responder também é uma pista, como o silêncio do capitão.

### 2.7. O encontro com a patrulha da Federação

**Cena do autor**, de 28/12/2026. [Item 162](../gdd_wip.md#162-o-que-cada-oficial-quer-e-esconde)

Só acontece fora de missão, como um encontro repentino. É o momento em que a tripulação descobre [quem o capitão foi](<../../WorldDocs/Base do Mundo.md#de-onde-veio-a-tripulação>), e em que a navegadora deixa de fingir que está tudo bem.

1. Uma das naves de patrulha mais fortes da Federação, maior que a Lumen, faz contato. A bordo estão só dois pilotos de baixa patente. Eles conhecem a história do almirante e, por ela, a da navegadora.
2. Eles reconhecem a voz do capitão e tentam humilhá-lo. O alvo é só ele: um traidor no comando de uma nave, que ainda destruiu em parte o sonho da aluna. A navegadora ouve tudo e quebra.
3. O protagonista pede a solução de disparo no drive da patrulha. Chama a navegadora para sentar ao lado, põe a mão dela no gatilho e a guia na mira. Os drives da Lumen são desligados, para reduzir a vibração.
4. Ela pergunta se ele tem certeza. Se ele confirma, é ela quem puxa o gatilho. O capitão não aprovou nada.
5. Com o tiro no caminho, vai uma mensagem: um presente da navegadora que foi reprovada três vezes.
6. O tiro entra por trás, dentro do drive. Ela sabe onde a patrulha guarda os registros: o computador fica alinhado ao drive. Os dois são destruídos.
7. Os pilotos da Lumen querem fugir. O capitão diz que não, e ninguém entende.
8. A patrulha ainda tem os thrusters e lança quatro mísseis, espalhados ao longo da Lumen. O capitão manda destruir três e desligar os PDCs da frente. O quarto acerta a frente da nave, sem ferir ninguém e sem atingir os drives. O jogador não tem como impedir.
9. Em silêncio, a tripulação ouve a última ordem: emitir um pedido de socorro, solicitando suporte da Federação.

```mermaid
flowchart LR
    A["A patrulha humilha o capitão"] --> B["A navegadora quebra"]
    B --> C{"O protagonista a chama para o tiro?"}
    C -->|"ela pergunta, ele confirma"| D["Ela atira no drive"]
    C -->|"ela pergunta, ele diz não"| E["Ela perde a confiança em si"]
    D --> F["Quatro mísseis, um acerta de propósito"]
    F --> G["A Lumen pede socorro à Federação"]
    E --> H["Ela se recupera com o tempo"]
```

*Figura. Os caminhos do encontro. Fonte: [item 162](../gdd_wip.md#162-o-que-cada-oficial-quer-e-esconde).*

**O que o socorro encontra.** Uma nave avariada pedindo ajuda e uma patrulha incapacitada. O único registro é o da Lumen, e ele mostra os mísseis. O disparo dela não aparece, porque o canhão é hidráulico e analógico.

**O relatório oficial.** Houve uma discussão gravada, quente, mas sem ameaças. A patrulha disparou sem autorização contra uma nave sem intenções hostis, que se defendeu sem matar os pilotos. A empresa nem precisa abafar o caso.

**Por que ninguém investiga.** De um lado, dois pilotos de baixa patente. Do outro, um almirante e uma das cadetes mais esforçadas que o alto escalão já viu. Para os oficiais, parece uma emboscada, e ninguém confere os momentos exatos dos impactos.

**O foco da cena.** Manter os pilotos vivos. É o que prova que a Lumen só queria se defender, e não destruir a nave.

**A escolha.** O jogo não oferece a cena. Pedir a solução é uma função comum do console. Dizer “não” quando ela pergunta é cruel, porque a iniciativa foi do jogador, e causa muitos problemas de autoconfiança nela. Ela se recupera com o tempo.

**O arco da navegadora.** Ela perdeu o sonho de servir na Federação e usa uma máscara. Mais adiante, percebe que o sonho já se realizou: está em uma tripulação com ambiente familiar, fazendo exatamente o que faria lá. O tiro também é a prova que ela queria dar, com o método que a academia não aceitou, e com a Federação olhando.

**Conferido com o que já está decidido**

- O [canhão de cima](#42-ler-um-alvo-e-travar-as-armas) não aceita LOCK e é mirado à mão. Travar avisaria a patrulha, e a leitura passiva não funciona em longa distância.
- Ele tem o próprio banco de capacitores, então só a recarga apareceria no consumo de energia.
- Ele começa o jogo como um painel fechado. O encontro precisa vir depois de ele ser instalado.
- Os 3 km da frente da nave não têm tripulação. Nenhum canhão alcança os primeiros 4,2 km à frente dela, e são os PDCs que cobrem esse trecho.
- O capitão delega ao CDC a autoridade de disparo e não pune decisões erradas.
- Sem sinalizador, não dá para pedir socorro. O encontro precisa ser em uma região com sinal.

**Sugestões**

- A patrulha é quase toda automática, e por isso só tem dois pilotos.
- O rastro que sobra é um projétil a menos. A responsável pela logística percebe e não pergunta.
- Não responder à navegadora também é uma escolha: o capitão decide no lugar do jogador.
- A patrulha que aparece na [virada](#7-o-que-falta-formalizar) é consequência desse tiro.

### 2.8. A atracação manual

**Ideia aceita pelo autor** em 28/12/2026, com as regras dele. [Item 117](../gdd_wip.md#117-atracar-uma-nave-do-porte-da-titan)

Um evento extremamente raro. A Lumen fica [sem energia](#44-quando-o-reator-passa-do-limite), a atracação automática não funciona, e alguém precisa fazer tudo à mão.

- **Como funciona.** É um sistema hidráulico de emergência. Alguém vai até a porta e move a nave centímetros ou milímetros, com monopropelente controlado por hidráulica, até encaixar. O gasto é tão baixo que conta como infinito.
- **Por que é perigoso.** Ninguém deveria estar perto da câmara durante uma atracação, em hipótese alguma. Por isso as sirenes de toda a região ficam ligadas até ela terminar.
- **O que um erro destrói.** Uma nave de 10 km não se parte ao meio. Um erro destruiria pelo menos a câmara de descompressão.

| O jogador | Quem está na porta | O que pode acontecer |
|---|---|---|
| Guia as coordenadas | A navegadora | Dá certo sempre |
| Vai até a porta | O protagonista | Pode errar e ficar gravemente ferido |

**Por que importa.** A navegadora foi expulsa da academia depois de um [acidente em uma atracação manual](<../../WorldDocs/Base do Mundo.md#de-onde-veio-a-tripulação>). Ela avisou do erro, e mandaram confiar. Na Lumen, escutam.

**Conferido**

- A nave só tem uma câmara atrás do acoplador. Sem ela e sem energia, a tripulação não passa para a estação.
- Encostar a 1 cm/s libera a energia de uns 25 a 50 kg de TNT, para uma massa estimada de 2 a 4 bilhões de toneladas.

**Sugestões**

- O jogo não conta que guiar é garantido.
- Sem energia não há sirene, e a nave encosta em silêncio.
- Se o jogador disse “não” à navegadora no [encontro com a patrulha](#27-o-encontro-com-a-patrulha-da-federação), ela hesita antes de avisar.

## 3. Comando, contratos e responsabilidade

**Exemplo do autor · A escolha de uma escala.** Na reunião convocada pelo capitão, o mecânico pode preferir um porto pequeno onde a nave consiga fazer manutenção. O chefe do CDC pode preferir seguir até um porto maior, mais distante, com outros serviços além da manutenção. Os dois participam da discussão. A decisão final sobre a rota é do capitão. O que se sabe sobre cada parada continua em aberto. [U38–U40, R04–R06, O02–O03]

**A rota no meio da viagem.** Decidido em 23/12/2026. [Item 22](../gdd_wip.md#22-influência-do-cdc-na-escolha-de-rotas)

- Os pilotos levam a nave, mas as ordens de rota vêm do capitão.
- Em uma batalha, é normal sair um pouco da rota.
- Quando um engajamento normal termina, a nave para. A tripulação passa os danos e os relatórios, e a nave volta para a rota, a menos que o capitão tenha outros planos.
- O capitão pode anunciar outra rota de repente. Isso leva a vários desfechos possíveis, e o jogador não tem agência nenhuma nessa decisão.

**A sugestão do jogador antes da viagem.** Decidido em 23/12/2026. Ele pode sugerir uma rota, mas geralmente não terá a opção. Quando tiver, o capitão quase só leva em conta o que tem fundamento no que já aconteceu. Se passar perto de um posto avançado levou a nave a um combate, ele vai lembrar disso e provavelmente aceitar ir por outro. Quanto menos combates, melhor.

**Sem explicação, não adianta.** A opção de sugerir às vezes aparece por acaso. Quando o capitão pergunta o motivo, a única resposta disponível é “...”, e ele não ouve. É assim que o jogador entende a regra.

**Onde isso mais importa: as luas do primeiro arco.** Perto de uma lua, a nave entra no alcance das armas que atiram da superfície para o espaço. No começo, é melhor pegar uma rota de 2 a 3 vezes mais longa do que se aproximar. Só no fim do jogo a Lumen tem meios de lidar com elas. Foi uma defesa dessas que quase destruiu a nave antes do jogo. Dá para passar mentindo para o pedágio, o que é comum longe da Terra, ou por brechas entre as torres de comunicação. [Chegar perto de uma lua](<../../WorldDocs/Base do Mundo.md#chegar-perto-de-uma-lua>)

```mermaid
flowchart LR
    V["Viagem na rota"] --> B["Engajamento, fora da rota"]
    B --> P["Parada: danos e relatórios"]
    P -->|"de costume"| V
    P -->|"o capitão muda os planos"| N["Outra rota, outros desfechos"]
    V -->|"o capitão avisa de repente"| N
```

*O que acontece com a rota depois de um combate e quando o capitão muda de ideia.*

**Leitura editorial.** Para isso, o jogo precisa guardar o que aconteceu em cada lugar: combates, perdas e paradas boas. Quando existe uma lembrança que sustenta a sugestão, ela aparece como resposta ao capitão, no lugar do “...”. Assim, ver uma resposta de verdade já mostra ao jogador que ele aprendeu alguma coisa.

**O protagonista conhece o outro lado dessas armas.** Ele operava as torres de uma lua, e luas e planetas usam os mesmos protocolos de defesa, só com alcances diferentes. Isso explica por que o capitão valoriza a experiência dele: a nave quase foi destruída por uma arma que ele conhece por dentro.

**Sugestão, a confirmar pelo autor.** Sobre luas, o protagonista teria fundamento desde o primeiro dia. Seria o único assunto em que o capitão o ouve antes de ele provar alguma coisa a bordo.

**Sugestão, a confirmar pelo autor.** A parada depois do combate é um bom momento para o jogador sair do console, andar pela ponte e ouvir o que cada um perdeu. Também é quando o jogo pode voltar ao ritmo da viagem.

O exemplo de U40 trata da escolha de rota. O de U28, na seção 5, trata da escolha entre contratos. Nenhum deles estabelece o que determina a disponibilidade de novas ofertas em O01-B.

| Aspecto | O que está definido e o que falta |
|---|---|
| Propósito do jogador | Responder pelo CDC durante a escolta e participar das decisões da tripulação. |
| Regras confirmadas | O capitão delega o disparo e mantém a responsabilidade final. Um contrato pode proibir que a Titan ataque primeiro. O capitão ampara, e não pune cada erro. [U34–U36] |
| O que entra | As condições do contrato, a delegação do capitão e o que se sabe do encontro. Falta como e quando isso aparece na tela. |
| O que sai | As ações do CDC dentro do que foi delegado. Falta o que acontece quando uma condição do contrato é quebrada. |
| Depende de | Capitão, contratos, tripulação, contatos e sistemas da nave. |
| Informação visível | Falta definir o que é comunicado sobre as regras e quando. Nada garante que o jogo as aplique sozinho. |
| Falhas | Uma nave não hostil pode ser destruída. As consequências de quebrar o contrato ainda não existem. [U28, U36] |
| Exemplo | Um contrato pode exigir que a tripulação só ataque se for atacada. Não está dito se um ataque à nave escoltada conta. |
| Estado | Só no papel. Nada foi verificado no jogo. |
| Em aberto | O04: o que conta como agressão, exceções, aviso e consequências. |

```mermaid
flowchart LR
    Captain["N03 · Capitão"] -->|"R01 · delega"| Authority["N20 · Autoridade de disparo do CDC"]
    Captain -->|"R02 · mantém a responsabilidade final"| Authority
    Conditions["N21 · Condições do contrato"] -->|"R03 · limitam a iniciativa"| Authority
    Captain -->|"R04 · convoca"| Briefing["N08 · Reunião dos chefes"]
    Player["N04 · Protagonista, chefe do CDC"] -->|"R05 · participa"| Briefing
    Briefing -->|"R06 · discute"| Routes["N09 · Rotas e paradas"]
```

*Figura 2. Quem decide o quê. Delegar o disparo não transfere a responsabilidade final. Fontes: U34–U36, U40 e R01–R06.*

## 4. Contatos e julgamento

| Aspecto | O que está definido e o que falta |
|---|---|
| Propósito do jogador | Decidir o que fazer com um contato sem tratar a detecção ou a identidade declarada como prova de hostilidade. |
| Regras confirmadas | Detectar uma nave grande não diz quem ela é. A identificação é um pedido ao transponder, separado da mira. O relay da escolta pode revelar o tipo da nave protegida, mas não o manifesto. Na distância extrema, a identificação não funciona. [U08, U25, U28] |
| O que entra | O que os sensores captam, a escolha do alvo e as tentativas de identificação. Faltam tempos, dados e como mostrar a incerteza. |
| O que sai | O que se sabe do contato e o limite de cada informação. Não existe uma classificação infalível de amigo ou inimigo. |
| Depende de | Sensores, transponders, relay da escolta, contexto do encontro e autoridade delegada. |
| Informação visível | Separar existência, seleção, identidade declarada, tipo de nave e julgamento de hostilidade. As cinco ações e os nomes delas estão em §4.2. |
| Falhas | O jogador pode atacar uma nave não hostil. Identidades falsas sofisticadas são raras, mas existem. Falta como verificá-las. [U09–U10, U28] |
| Exemplo | Um contato distante aparece enquanto a Titan leva uma carga perigosa. O contexto preocupa, mas não prova hostilidade. [U28] |
| Estado | Só no papel. Nenhuma identificação funcional foi verificada. |
| Em aberto | O05: quem se aproxima e quem é intruso. O07: quando o jogador descobre o que destruiu. |

**Os módulos das outras naves.** Decidido em 28/12/2026. Todas as naves têm um sistema básico de módulos. Ele não chega ao nível de simulação da Lumen. Serve para desativar um sistema, como o drive, sem explodir a nave. Para acertar um módulo, a ampliação da câmera é essencial no cálculo da solução. [Item 162](../gdd_wip.md#162-o-que-cada-oficial-quer-e-esconde)

### 4.1. Um disparo no limite do alcance

Os combates acontecem a milhões de quilômetros, e um projétil real levaria horas para chegar. O jogo dobra a física para o resultado sair em **15 a 30 segundos**, de nave contra nave. A regra é a mesma quando a Titan atira e quando atiram nela. [Item 140](../gdd_wip.md#140-o-tempo-de-um-disparo) · [Item 29](../gdd_wip.md#29-representação-do-distante-ao-local)

1. O projétil muda de faixa de radar. Nesse momento, o jogo já sabe onde ele e o alvo estariam horas depois.
2. Um sorteio decide se o alvo percebe o tiro, e em que momento. A chance cresce quando o projétil chega perto e quando há mais disparos na mesma salva.
3. Se perceber a tempo, o alvo tenta mudar de curso, e outra probabilidade decide se o tiro acertou. Quanto mais cedo ele percebe, mais fácil é escapar.
4. Se não perceber, ou se perceber tarde demais, ele vai estar na posição prevista e, na maioria das vezes, é atingido.

```mermaid
flowchart LR
    S["Disparo"] --> B["O projétil muda de faixa de radar"]
    B --> Q{"O alvo percebe? Quando?"}
    Q -->|"sim, a tempo"| M["Tenta mudar de curso"]
    Q -->|"não, ou tarde demais"| P["Segue até a posição prevista"]
    M --> H{"Acertou?"}
    P --> H
    X["Calibração da arma e estabilização de quem atira"] --> H
    C["Classe, ângulo e rumo do alvo"] --> H
```

*Figura 3. Como o jogo resolve um disparo muito distante.*

**Quando o alvo percebe.** A chance quase não cresce enquanto o projétil está longe e dispara quando ele chega perto.

![Desenho com dois eixos pretos. Uma linha vermelha corre quase reta da esquerda para a direita e sobe de repente perto do eixo vertical. Uma linha verde vertical corta a curva pouco antes do eixo.](images/autor/curva-de-percepcao-2.png)

*Figura 4. Desenho do autor. O eixo vertical preto é o alvo, e a linha vermelha é a percepção conforme o projétil se aproxima. A linha verde é o limite da nave: depois dela, não dá mais tempo de desviar.*

- **Salva.** Os disparos seguidos contam juntos e aumentam a chance. Depois de uns 7 segundos sem atirar, o próximo disparo já é de outra salva.
- **Uma conta só.** Ao engajar, a simulação das duas naves tem todos os dados uma da outra, inclusive quantos disparos vêm vindo. Com 20 disparos, basta recalcular com o número atual, sem somar um por um.
- **Limite de cada nave.** Cada nave tem um valor próprio. Quem percebe depois dele não consegue mais sair da frente. O sorteio de acerto continua separado, e o tiro ainda pode errar.

*Leitura editorial, para chegar na curva do desenho:*

`exposição = k · N · (T / t − 1)`

`chance = 1 − e^(−exposição)`

`T` é o tempo total de voo, `t` é o tempo que falta, `N` é o número de disparos da salva e `k` é a facilidade com que aquela nave percebe. A exposição é a curva do desenho, uma hipérbole. A segunda linha só impede a chance de passar de 100%. Um sorteio por salva basta para saber em que momento o alvo percebe.

Com `k` de 0,1 e um disparo de 30 segundos:

| Faltam | 25 s | 20 s | 15 s | 10 s | 7 s | 5 s | 3 s | 1 s |
|---|---|---|---|---|---|---|---|---|
| Chance de já ter percebido | 2% | 5% | 10% | 18% | 28% | 39% | 59% | 94% |

Chance de perceber antes do limite, se ele for de 7 segundos:

| Voo | 1 disparo | 3 | 5 | 20 |
|---|---|---|---|---|
| 30 s | 28% | 63% | 81% | quase 100% |
| 15 s | 11% | 29% | 44% | 90% |

No limite do alcance, a conta zera entre uma salva e outra. Atirar com mais de 7 segundos de intervalo deixa os projéteis muito distantes entre si. Em distâncias menores, continua em aberto, porque esse truque pode não funcionar. Faltam também o `k` e o limite de cada classe. A tripulação e o capitão inimigo só devem agir com o que já perceberam, mesmo que a simulação saiba de tudo.

**O que pesa no acerto**

- **O alvo.** A classe dá uma faixa de tamanhos laterais e verticais. O radar e o lidar Doppler medem o ângulo e o rumo. Juntos, dizem o tamanho que a nave oferece ao tiro.
- **Quem atira.** A calibração da arma e a estabilização da nave. A 1 milhão de km, 0,2 mm de desvio na boca de um canhão de 450 m já tira o tiro de um alvo da altura da Titan.

**Uma nave muito distante são menos de dez números.** Ela não precisa de imagem, só dos dados da simulação. *Leitura editorial:* posição (3), velocidade (3), para onde aponta (2) e classe (1) somam nove. A classe traz o resto, como tamanho e aceleração.

**Nave contra estação.** Decidido em 23/12/2026. Os 15 a 30 segundos valem de nave contra nave. Contra uma estação, a situação é outra:

- Ela é pelo menos algumas ordens de magnitude maior que uma nave e fica quase parada. Não precisa ser prevista e não desvia. [Como é uma estação](<../../WorldDocs/Base do Mundo.md#como-é-uma-estação>)
- Ela é comprida, mas fina: uma espinha com anéis e radiadores, e quase tudo em volta é vazio. Ainda dá para errar.
- Existe munição especializada em stealth.
- O canhão de cima tem um potencial de energia muito maior para disparos únicos, e o projétil dele sai mais rápido.

*Leitura editorial:* contra uma estação, o mais difícil não é acertar, e sim ela não perceber a tempo de avisar. Na conta acima, um projétil mais rápido diminui `T`, e a munição stealth diminui `k`. Os dois juntos, no canhão de cima, são o que permite calar o [pedágio de uma lua](<../../WorldDocs/Base do Mundo.md#chegar-perto-de-uma-lua>) no fim do jogo. Falta o tempo de voo contra uma estação.

**O projétil no radar.** O jogador vê o projétil e a contagem até o impacto. A velocidade dele é virtual e cresce a cada faixa que cruza. Como o radar é logarítmico, uma velocidade que cresce junto com a distância aparece na tela como um avanço constante. Com um projétil de 100 km/s e limite de 1 milhão de km:

| Tempo total | Voo real até | Depois, para cada distância dez vezes maior |
|---|---|---|
| 15 s | 153 km | 3,5 s |
| 30 s | 333 km | 7,7 s |

**A fuga da Titan.** Em combate, a torreta principal fica apontada para o inimigo enquanto a nave gira em pitch e acelera. O pitch rápido, o roll e os drives permitem uma fuga com força G alta. A conta usa a massa e os thrusters do modelo atual:

| Tempo que sobra ao perceber | Aceleração para escapar com pitch | Só acelerando em linha reta |
|---|---|---|
| 15 s | 0,7 g | 3,7 g |
| 10 s | 2,9 g | 8,2 g |
| 7 s | 8,7 g | 16,8 g |
| 5 s | 28 g, inviável | 33 g, inviável |

O limite da Titan sai desta conta: uns 7 segundos, se os drives chegarem a 9 g, ou uns 10 segundos, se chegarem a 3 g.

Então 15 a 30 segundos servem de referência: quem percebe cedo escapa com folga, e quem percebe nos últimos dez segundos precisa da manobra violenta. A aceleração máxima dos drives ainda não foi definida. [Manobras](<../../WorldDocs/Titan Class Design.md#maneuvering>)

A espera faz parte da experiência. O autor compara com um sniper, que também convive com o atraso do tiro. Atirar dessa distância é uma aposta: gasta quase toda a energia e pode errar. [U05–U06]

### 4.2. Ler um alvo e travar as armas

**Decidido** em 23/12/2026. [Item 169](../gdd_wip.md#169-os-nomes-de-mirar-e-identificar)

| Nome | O que faz | O que pede | O alvo percebe? |
|---|---|---|---|
| **TRACK** | Sensor ativo no alvo. Lê só a velocidade e a trajetória, sem o transponder. | Uns 2 ou 3 segundos. | Só depois de 15 segundos somados. |
| **INTERROGATE** | Sensor ativo no alvo. Captura as informações dele e lê o transponder. | Leva mais tempo. | Sim, recebe um ping de que está sendo lido. |
| **STARE** | Sensor passivo. Coleta informações aos poucos e gera uma solução de tiro. | Linha de visão estável por uns 25 a 30 segundos, ou mais se o alvo estiver perto. Não funciona em longa distância. | Não. |
| **LOCK TARGET** | Trava as armas no alvo. | A velocidade e a trajetória dele. | Não está dito. |
| **LOCK SOLUTION** | Trava as armas onde elas precisam apontar para acertar. | Uma solução de tiro válida, que sai dos cálculos balísticos. | Não está dito. |

- **O que o transponder diz.** O tipo da nave, a classe do casco e um rating de tamanho, de A a F. Um transponder falso só consegue mudar o tipo. A classe e o rating vêm do primeiro projeto da nave, então uma variante heavy, bem maior e mais armada, não aparece. Um X quer dizer que não dá para diagnosticar. Decidido em 28/12/2026. [Classificação](<../../WorldDocs/Base do Mundo.md#como-as-naves-são-classificadas>)
- **Os 15 segundos somam, em uma conta por nave.** Desligar e religar o radar não zera a conta.
- **Vale para os dois lados.** O inimigo lê a Lumen pelas mesmas regras. É assim que uma nave stealth chega perto sem ser notada.
- **O que foi lido fica guardado.** Desligar o radar não apaga a velocidade nem a trajetória, mas a solução começa a envelhecer.
- **LOCK alterna entre TARGET e SOLUTION.** O console avisa quando a solução é gerada, quando ela expira, e quando o jogador tenta escolher uma que não existe.
- **No STARE, quanto mais longe, mais rápido.** O tempo para gerar a solução é inversamente proporcional à distância, até um tempo mínimo. De perto, demora mais.
- **O canhão de cima não aceita LOCK, mas precisa da solução.** Ele é hidráulico, e a mira é manual. A solução de tiro aparece como uma marca na tela, porque a essa distância não dá para ver nem um ponto do alvo. [De onde se controla cada arma](#15-decks-de-comando)
- **O sensor passivo depende da nave.** Ela precisa acompanhar o movimento angular do alvo. Painéis no mesmo ângulo podem acelerar a leitura. Painéis em ângulos diferentes não, porque a nave é coberta de sensores e ficaria fácil demais.

**Quando o radar desliga, a solução envelhece**

| Tempo com o radar desligado | Como a solução aparece | LOCK SOLUTION |
|---|---|---|
| Até uns 10 segundos | Incerta, com alta confiabilidade | Trava |
| De 10 a 20 segundos | Incerta, com baixa confiabilidade | Trava |
| Depois de 20 segundos | Expirada. Um botão escolhe se ela some do console ou continua visível. | Não trava. O tiro manual na solução visível ainda é possível. |

**Leitura editorial, conferida com a nave**

- **Virar primeiro, ler depois.** Com os valores atuais do jogo, a torreta principal gira 30° em 11 segundos, 60° em 17 e 90° em 23. Em 10 segundos de alta confiabilidade ela gira uns 25°, e em 20 segundos, uns 73°. LOCK TARGET aproxima a torreta antes, e LOCK SOLUTION faz só a correção final. Esses tempos mudam com o peso e com o motor, em [§4.3](#43-montar-a-torreta).
- **Quanto dura o silêncio.** Lendo por 2 ou 3 segundos e desligando até quase expirar, os 15 segundos mantêm uma solução viva por uns 2 minutos. Só com alta confiabilidade, dura pouco mais de 1 minuto.

- **Por que a regra do STARE funciona.** Um alvo distante quase não muda de direção, e acompanhar é fácil. Um alvo perto cruza rápido, e a nave tem de girar mais.
- **Longe é silêncio, perto é barulho.** Dentro do alcance do STARE, dá para atirar sem nunca avisar o alvo. De perto, falta tempo, e o TRACK volta a valer a pena. Como as regras valem para os dois lados, a Lumen também pode levar um tiro sem receber ping nenhum.

**Sugestão, a confirmar pelo autor**

- **30 segundos com um painel, e 25 com todos os do mesmo lado.** Assim, mostrar o lado certo da nave ajuda, sem ficar fácil demais.
- **A confiabilidade conta o tempo, e não a verdade.** Se o alvo mudar de curso com o radar desligado, o console não sabe e continua mostrando confiança alta.
- **Interrogar lê o que a nave diz. Observar lê o que ela é.** Se os dois não baterem, o transponder é falso. Isso responderia ao [item 71](../gdd_wip.md#71-evidências-conflitantes-sobre-um-contato).
- **COAST** é o termo real para um alvo que virou só previsão. Pode ser o rótulo da solução que está envelhecendo.

**Em aberto**

- Se “por nave” quer dizer que cada nave lida tem a própria conta, que é a leitura usada aqui, e se a conta zera em algum momento.
- O tempo mínimo do STARE, que pode ser os 25 a 30 segundos, o alcance máximo dele e quanto ele demora de perto.
- O que mais o STARE revela, além da solução.
- Se o alvo percebe que está na mira.
- Se os 2 ou 3 segundos do TRACK valem em qualquer distância. A luz leva 7 segundos para ir e voltar a 1 milhão de km.

### 4.3. Montar a torreta

**Decidido** em 23/12/2026. [Item 57](../gdd_wip.md#57-o-que-as-melhorias-da-torreta-permitem-ajustar)

- A torreta é altamente customizável durante o jogo. Dá para trocar até o motor inteiro.
- A composição de barrels, resfriamento e alimentação de munição decide o papel dela. O autor deu dois extremos:
  - **Bullet hell:** muitos projéteis, sem parar.
  - **Duelo:** um tiro só, de longa distância.
- O motor precisa ser mais forte do que o atual, por causa dos pesos novos.
- O jogador vai querer guardar motores diferentes a bordo, porque o motor ideal é difícil de achar para comprar.
- Portos e estações de médio porte trocam peças, mas não vendem.
- A potência do motor chega ao turntable pela transmissão.
- **Os canhões principais também são encaixados**, mas em motores, e não em um hardpoint. A composição inteira precisa ser compatível: o motor com a transmissão, e os dois com a junção do turntable.
- Dá para trocar o motor em voo, em teoria. A junção com o turntable precisa ser compatível. Sem isso, é como acoplar a transmissão de uma Ferrari em um Fusca.

**Munição e barrels**

**Decidido** em 30/12/2026.

- O barrel é um dos fatores que decidem a munição que a arma aceita.
- A torreta central e os canhões da frente aceitam tipos diferentes de munição.
- No começo do jogo, as duas usam os mesmos tipos, os mais comuns.
- Enquanto os barrels aceitarem a mesma munição, as duas armas podem compartilhá-la.
- Os canhões da frente têm mais opções de barrels, para tipos específicos, inclusive munições superespecializadas.

- A munição comum chega à frente pelo trilho que atravessa a nave. Cada viagem leva uns 3 minutos, então a frente não se reabastece depressa no meio de uma luta.

| Arma | Munição | Variação de tipos |
|---|---|---|
| PDC | Calibre baixo a médio | |
| Interceptador | Calibre alto, especializado | |
| Canhão de baixa potência | Calibre médio a alto | Pequena |
| Canhão de média potência | EM pallet rounds | É aqui que o tipo de munição varia |
| Canhão de alta potência | EM pallet rounds | É aqui que o tipo de munição varia |

- **Os de média potência são a torreta central e os canhões da frente.** Eles são canhões eletromagnéticos por dois motivos: sem isso, a nave não teria espaço para guardar munição suficiente, e não daria para controlar a velocidade do projétil.
- Cada torreta central tem os próprios capacitores, um banco acima dela e outro abaixo. Por dentro, são clusters com milhares ou milhões de células, e é isso que permite subir muito a cadência. O jogo não simula célula por célula.
- **O teto da cadência é a energia.** Os clusters carregam em velocidade variável, então a cadência pode subir bem mais. O limite teórico é quanta energia a nave consegue levar até eles.
- **Quem controla esse teto é a bus de energia**, enquanto o reator der energia infinita. A bus pode ser reconfigurada para liberar mais. Forçada demais, ela pode desarmar e deixar a nave sem energia.
- **Por padrão, a bus libera mais energia para tudo**, inclusive os trilhos de munição, e a recarga fica mais rápida. Também dá para ajustar cada parte sozinha.
- **Com energia sobrando, o limite passa a ser o amortecedor do canhão.** Assim que o barrel volta à posição, ele já pode ser recarregado e disparado. O último limite é a temperatura.
- **O recuo é freado por energia e atrito.** Quanto mais rápido o projétil, mais rápido o recuo. Com menos energia, o atrito aumenta e o barrel se desgasta mais. Com mais energia, ele se desgasta menos e esquenta mais.

*Leitura editorial, a confirmar:* os de baixa potência são as torretas de alto calibre dos conjuntos laterais, e os de alta são os dois de cima. “EM pallet” seria um projétil lançado por força eletromagnética.

*Leitura editorial:* a velocidade do projétil e a cadência disputam a mesma energia. A simulação já tem um controle de velocidade, de 50% a 150%, e o gasto cresce com o quadrado dela. Um tiro mais rápido dá menos tempo para o alvo [perceber](#41-um-disparo-no-limite-do-alcance).

**Já na simulação**, com números provisórios. Uma torreta central parada, com três barrels e o projétil na velocidade normal:

| Bus | Tiros no primeiro minuto | Por minuto, nos quatro seguintes | O que segura |
|---|---|---|---|
| Normal | 28 | 22 | A alimentação de munição |
| Liberada 4 vezes | 57 | 27 | A volta do barrel, depois o calor |
| Liberada 8 vezes | 60 | 32 | O calor |
| Liberada 20 vezes | 45 | 5 | Falta energia para a própria torreta, e a bus desarma |
| Com ajuste fino | 64 | 38 | A volta do barrel e o calor |

Com o projétil na metade da velocidade, o primeiro minuto chega a 114 tiros. No começo do jogo, com um canhão só, são 13 tiros no primeiro minuto com a bus normal, e 25 com ela liberada 4 vezes. [Simulação](<../../WorldDocs/Ship Simulation.md>)

**No console:** a página BUS CONTROL do Kestrel tem um cursor geral e um para cada parte: clusters, munição, freio do recuo e bombas de resfriamento. Cada parte segue o geral até ser ajustada sozinha. A página mostra só o que acontece agora, sem avisar onde fica o perigo. [Simulação](<../../WorldDocs/Ship Simulation.md>)

*Sugestão:* perder clusters em combate deixa a torreta mais lenta, em vez de pará-la.

*Leitura editorial:* trocar o barrel de um canhão da frente vira uma escolha. O jogador ganha uma munição especial e pode perder o estoque que dividia com a torreta central.

**“Fuel” injection e overload**

| Controle ou peça | O que faz |
|---|---|
| “Fuel” injection | Começa em 0, e aumentar funciona como um afterburner. O motor é elétrico: ele recebe mais corrente do reator, pelos distribuidores de energia da nave e por um conversor, e fluido de resfriamento direto no enrolamento, que sai como vapor no espaço. Precisa de um motor compatível. Os capacitores ficam para as armas. |
| Overload | É um sistema de segurança. Destrava a transmissão e permite injeções ainda maiores. Precisa de uma transmissão compatível. |
| Transmissão travada | É o padrão de todas. Se a carga elétrica passar do que ela aguenta, provavelmente por uma configuração errada, ela limita a força e se desgasta. |
| Transmissão sem overload | Desconecta sozinha a partir de um limiar acima do que aguenta. |
| Turntable | Tem frenagem ativa automática, que compensa a força do giro. |
| Freio | É hidráulico, e a energia serve para mantê-lo solto. Se a transmissão falhar, nada o segura, e ele cai com força máxima no turntable e freia por fricção. O gasto de mantê-lo solto não entra na conta. |

**O que a simulação 2D já faz.** O autor indicou o Weapons Lab, que simula o motor, uma transmissão automática de quatro marchas e a torreta.

- **Um motor forte demais encaixa e rende mal.** A transmissão segura a força no limite dela. Um motor 4 vezes mais forte gira no mesmo tempo do original e nada se desgasta, nem no Overload. As regras acima mudam isso: agora há desgaste.
- **As marchas se desgastam por outros motivos**, como forçar o motor no Overload. Abaixo de 60% a marcha perde eficiência, e abaixo de 15% ela para. Se parar fazendo força, trava a transmissão inteira.
- **O conserto já existe:** desconectar, esperar a torreta parar, consertar e reconectar.
- **A Lumen ainda usa uma marcha só.**

**Leitura editorial, testada com o mesmo código**

Torreta da Lumen com o dobro do peso, e o freio acompanhando:

| Montagem | Gira 5° | 30° | 90° | 170° |
|---|---|---|---|---|
| Motor de hoje, 1 marcha | 5,2 s | 13,2 s | 25,9 s | 43 s |
| Motor de hoje, 4 marchas | 5,1 s | 12,8 s | 23,6 s | 34 s |
| Motor 4 vezes mais forte, transmissão de hoje, 1 marcha | 5,1 s | 12,4 s | 24,9 s | 42 s |
| Motor 4 vezes mais forte, transmissão à altura, 1 marcha | 3,7 s | 9,6 s | 22,1 s | 39 s |
| Motor 4 vezes mais forte, transmissão à altura, 4 marchas | 3,6 s | 9,1 s | 16,7 s | 26 s |

- **A transmissão decide o começo do giro, e as marchas decidem os giros grandes.** Trocar só o motor quase não muda nada.
- **Com marchas, o motor mais forte ganha em tudo.** Para valer a pena guardar motores diferentes, eles precisam diferir em mais do que força: calor, consumo de energia, peso e barulho, por exemplo.
- **Um motor reserva cabe.** No estudo atual, motor e caixa de redução pesam 5,6 milhões de toneladas. É uns 2% da carga da Lumen, então cada um a bordo troca um pouco de carga por opções.

**Protótipo das regras de injeção, com a torreta de hoje e 1 marcha**

| Configuração | 30° | 90° | Carga na transmissão | Trava depois de |
|---|---|---|---|---|
| Potência em 60%, sem injeção | 11,8 s | 22,2 s | No limite | Não trava |
| Potência em 100%, sem injeção | 10,8 s | 20,1 s | 1,3 vez o limite | Mais de 170 giros de 90° |
| 100%, injeção em 50%, travada | 10,1 s | 18,7 s | 1,9 vez | 26 giros |
| 100%, injeção em 100%, travada | 10,1 s | 18,6 s | 2,6 vezes | 7 giros |
| 100%, injeção em 50%, overload | 9,4 s | 18 s | 1,9 vez | 38 giros |
| 100%, injeção em 100%, overload | 8,8 s | 17,2 s | 2,6 vezes | 13 giros |
| A mesma, com o dobro do freio | 7,4 s | 15,8 s | 2,6 vezes | 13 giros |

- **A regra da configuração errada já aparece hoje.** Com a potência acima de uns 60%, a torreta atual passa do que a transmissão aguenta na arrancada.
- **Travada, injetar demais só estraga.** De 50% para 100%, o giro não melhora, e o desgaste triplica.
- **Depois da transmissão, quem segura é o freio.** Com o dobro do freio, a injeção máxima ganha mais 1,4 segundo.
- **A injeção disputa o reator.** Na torreta com o dobro do peso, o pico de potência vai de 2 TW para quase 5 com 1,5 vez a corrente, e para quase 9 com 2 vezes. Os drives e a recarga das armas também usam o reator. O próprio CDC decide quanto injetar, sem pedir permissão, e responde pelo que acontece com o [reator](#44-quando-o-reator-passa-do-limite).
- **O caminho da energia já está desenhado.** O reator alimenta os dois distribuidores principais, no L1 e no L5, e eles alimentam os distribuidores locais, um em cada nó. O conversor fica dentro de cada torreta, e entrou nos desenhos da proposta 2.6. [Linhas da nave](<../../WorldDocs/Titan Class Design.md#generation-26-access-lines-ammunition-and-pressure>)
- **A injeção depende da nave inteira.** Com as linhas cortadas, o distribuidor local mantém a torreta só por um tempo. Em modo stealth, com o reator no mínimo, a injeção só poderia vir das baterias.
- **O freio hidráulico para a torreta em segundos.** Com a força de freio de hoje, ela para em 3 segundos e 8° na velocidade normal, e em 5 segundos e 18° com injeção máxima. Hoje, o simulador faz o contrário: desconectar solta o freio, e a torreta giraria sozinha por quase 9 minutos.
- **Sem transmissão, a torreta não gira.** Ela fica presa onde parou até a transmissão voltar.

**Sugestão, a confirmar pelo autor**

- **Desconectar em 1,5 vez o limite.** A torreta de hoje em potência máxima não desconecta, mas uma injeção de 50% já desconecta.
- **O freio também seria uma peça para trocar.**
- **Sem energia na torreta, o freio cai do mesmo jeito.** Cortar a linha de força prende a torreta onde ela está.
- **Trazer as quatro marchas para a Lumen.**
- **Em voo, trocar só o motor**, se ele servir na transmissão instalada. Trocar a transmissão inteira fica para um porto médio, que continua útil mesmo para quem leva os motores a bordo.

**Em aberto**

- Quanta potência o reator pode ceder, e quanto fluido cada injeção gasta.
- Onde se compram peças, já que os portos médios só trocam.
- Quanto tempo e dinheiro custa uma troca.

### 4.4. Quando o reator passa do limite

**Decidido** em 23/12/2026. [Item 50](../gdd_wip.md#50-prioridade-quando-falta-energia-elétrica)

Forçar o reator só o afoga. Ele não derrete nem explode. O jogador percebe pela própria sala, etapa por etapa:

| Temperatura, do que ele aguenta | O que acontece |
|---|---|
| 60% | O reator começa a se desgastar. |
| 70% | Painéis e botões começam a esmaecer. A nave perde um pouco de estabilidade, e fica mais difícil mirar. |
| 80% | As luzes começam a piscar, sem chegar a atrapalhar. |
| 85% | Corte da energia não essencial. As luzes se apagam, e o suporte de vida desliga. O oxigênio fica limitado. |
| 90% | Os botões se apagam, mas ainda funcionam. Só as telas do console ficam ligadas. |
| 95% | Desligamento total. As torretas perdem a energia, menos o canhão de cima. Só as telas do console e os displays da nave seguem ligados, em modo de emergência. |

- **O alerta por cores apaga junto**, aos 85%. O escuro vira o último aviso: a situação é séria, e ninguém deve tirar o cinto. [Item 78](../gdd_wip.md#78-avisos-por-canais-diferentes)
- **As telas ficam por último de propósito.** Na teoria, elas apagariam antes dos botões, mas o jogador ficaria às cegas.
- **O último tiro.** O canhão de cima, que o autor também chama de torreta frontal, é hidráulico e tem o próprio banco de capacitores. Ele pode dar um único tiro com a nave inteira desligada. Ainda gira, bem devagar, mas nada estabiliza a nave, e o alvo precisa estar alinhado.
- **Sem energia nas buses, as telas falham.** Se nenhuma bus tem energia, cada tela do console pisca, mostra estática e volta, em intervalos sorteados. Nenhuma fica apagada de vez. Decidido em 30/12/2026. [Simulação](<../../WorldDocs/Ship Simulation.md#decided-by-the-owner>)
- **As câmeras continuam funcionando** pelo console. Elas não entram no consumo de energia.
- **Depois do desligamento**, quem sobreviver precisa religar o reator a frio. Leva um tempo, e a nave tem de ser preparada. O reator tem baterias internas só para isso, que fazem parte dele. Não dá para drená-las.
- **Dá para deixar tudo preparado antes.** Para um stealth de verdade, o reator fica desligado e a nave, pronta. Ela vai de 0 a 100% de potência em 0,01 segundo, junto com os cinco drives em 100%.

**Leitura editorial**

- **A física concorda.** Um reator de fusão forçado além do limite perde a reação e apaga. Não há como ele derreter como um reator de fissão.
- **O oxigênio sozinho não aperta.** A ponte tem uns 9 mil metros cúbicos de ar. Para 15 pessoas, dá mais de um mês. O perigo rápido de verdade é outro: com os drives desligados e sem ventilação, o ar parado junta gás carbônico em volta do rosto de cada um.
- **O último tiro depende de uma solução velha.** Sem radar, nenhuma solução nova aparece. Resta a que já existia, mesmo expirada, se o jogador escolheu deixá-la visível no console. Contra um alvo de longe, sem ela não há onde mirar.
- **O canhão de cima combina com a cena.** Ele só gira 30° para cada lado, então quase sempre é a nave que precisa estar apontada. É o canhão eletromagnético, que depende mesmo de capacitores.
- **A reserva local não salva as outras torretas.** Ela cobre uma linha cortada por um tempo. No desligamento total, vale a regra acima.
- **O empurrão atravessa a nave.** Com os drives em 100% de uma vez, a força percorre o casco como o som no aço. A frente só começa a se mover uns 2 segundos depois de trás.

**Sugestão, a confirmar pelo autor**

- **A tripulação precisa estar presa** antes da partida em 0,01 segundo, como no aviso de força G alta.
- **O giro lento vem da pressão guardada.** A central hidráulica do projeto já tem acumuladores. Sem as bombas, eles moveriam o canhão devagar, até a pressão acabar.

**Em aberto**

- Se os sensores ativos e a recarga das armas também só caem no desligamento.
- Quanto tempo leva para esfriar, e quando cada sistema volta.
- Quanto tempo leva uma partida a frio sem preparo, e por quanto tempo a nave aguenta ficar preparada.

### 4.5. Os painéis do casco

**Decidido** em 23/12/2026. [Item 37](../gdd_wip.md#37-equipamento-inicial-ainda-a-identificar)

O casco é dividido em painéis. Cada um tem:

- pontos de vida;
- uma porcentagem de bloqueio;
- outros atributos, como influência no stealth, absorção de calor, que ajuda contra explosões, e proteção contra munição antiblindagem.

O jogo simplifica de propósito. Na vida real, a defesa contra munição antiblindagem costuma ser a blindagem reativa explosiva, e ela não será simulada.

**Como um painel quebra**

```mermaid
flowchart LR
    P["Painel inteiro"] -->|"dano acima do limite"| M["Mosaico de mini painéis"]
    M -->|"um tiro de médio calibre"| D["Some o mini painel atingido, com os vizinhos"]
    D -->|"outro tiro no mesmo lugar"| C["Atravessa o casco"]
    C --> L["Linhas cortadas, módulos danificados ou destruídos"]
```

- Os mini painéis têm uma resistência baixíssima. Um tiro de médio calibre ainda não atravessa, mas destrói o que acertar e os vizinhos.
- Se o tiro chega ao casco, ele perfura. Pode cortar linhas de energia e danificar, desabilitar ou destruir módulos inteiros.
- **Ninguém morre com esses tiros, mas a tripulação pode se ferir.** Uma salva de alto calibre pode causar danos internos e espalhar estilhaços.
- **O roll protege e ataca.** O autor já o planejava para acompanhar alvos e trocar de torreta. Combinado com o pitch rápido, ele alinha depressa as quatro torretas laterais. Ele também esconde o lado com painéis quebrados. [Manobras](<../../WorldDocs/Titan Class Design.md#maneuvering>)
- **Meia-volta em 10 segundos.** No meio e no fim do jogo, com thrusters dos tiers altos em overload, de 400% a 800% da potência. Isso quase os derrete, e trocar todos vira rotina. Antes disso, quase nunca se vira mais de 30°.
- **O médio calibre é uma ameaça extrema.** Mais adiante, até os PDCs vão usá-lo, e eles atiram muito rápido.

**Como o jogo protege a tripulação.** Decidido em 25/12/2026. É uma regra interna, por conveniência, e o jogo nunca a conta ao jogador. Ela evita que um tiro perdido mate, por acaso, alguém como o capitão.

- **O tiro que abre o casco.** Se ele estiver alinhado com um tripulante, é destruído no impacto, como uma bala contra uma parede de aço.
- **O tiro que entra por um buraco já aberto.** Passar exatamente por ali é quase impossível. Se acontecer, e ele estiver alinhado com um tripulante, uma barreira invisível o destrói. A justificativa é que ele raspou na borda do casco.

**Morte na história.** Ninguém do elenco principal morre por azar. Em 31/12/2026, o autor passou a querer mortes escolhidas de antemão, cada uma em um momento específico da história, e nunca por acidente de combate. Para a perda não pesar demais, a tripulação passou a ter cinco anos de Lumen, e não quinze. Falta dizer quem morre, quando, e [quem assume a função](../gdd_wip.md#94-quando-alguém-vai-embora-de-vez). [Item 155](../gdd_wip.md#155-como-a-titan-foi-comprada)

- *Leitura editorial:* os cinco anos aliviam a perda de quem entrou com a nave, como os pilotos auxiliares, o mecânico e os first officers. O capitão, a navegadora, o piloto e o engenheiro se conhecem de antes, e perder um deles continua pesando muito.
- *Sugestão:* variar quando cada um entrou. Quem vai morrer pode estar a bordo há um ou dois anos.

O que muda no jogo quando alguém se fere fica para depois, a pedido do autor.

**As marcas de combate ficam.** Decidido em 25/12/2026. A corporação ajuda a restaurar a nave, mas não a limpar a blindagem. As marcas de tiros que ricochetearam e de explosões próximas só saem se a tripulação pagar.

**O peso da blindagem não segue a vida real.** Decidido em 23/12/2026. As placas usam ligas diferentes, até inventadas, para não precisar engrossar tanto. Senão a nave ficaria imóvel.

**Leitura editorial, testada**

- **A liga.** Para usar 10% da espessura desenhada sem pesar mais do que hoje, ela precisa ser 3,4 vezes mais leve que o aço. Para 25%, 8,5 vezes.
- **Quantos tiros um painel quebrado aguenta**, com os tiros caindo ao acaso nele:

  | Mini painéis | Tiros até atravessar, em média | O segundo tiro já atravessa |
  |---|---|---|
  | 16 | 2,8 | 40% das vezes |
  | 36 | 3,6 | 20% |
  | 100 | 5,3 | 8% |

  Uma rajada de PDC passa disso em um instante. O número de mini painéis é um ajuste fino da dificuldade.
- **Virar a nave tem preço no começo.** Com os thrusters de hoje, meia-volta de roll leva uns 47 segundos. Uma solução de tiro expira em 20, então ela precisa ser refeita no meio do caminho ou do outro lado. Com meia-volta em 10 segundos, ela sobrevive.
- **O que há atrás de cada painel já existe.** A posição de cada módulo e de cada linha está no layout da nave. O jogo pode usá-la para saber o que o tiro atinge.

**Em estudo pelo autor**

- Como a simulação de impacto funciona.
- Uma arma traseira igual à de cima, e o casco um pouco mais alto.

## 5. Exemplo do autor · Duas entregas na mesma lua

O capitão apresenta duas ofertas à tripulação. Um contrato leva equipamento militar de alto nível a um posto envolvido na conquista de uma lua. O outro leva equipamentos médicos e suprimentos ao posto do lado oposto. Grandes corporações têm interesse em que uma das entregas chegue e a outra seja destruída. [U28]

Fora das rotas habituais, aparece um contato. O jogador sabe o que está escoltando e tem razão para se preocupar. Ainda assim, não sabe se o contato é hostil. Se a decisão levar à destruição de uma nave não hostil, o capitão pode tentar confortá-lo. Para o autor, esse amparo pode aumentar o peso da decisão na consciência do jogador. A intenção é preservar a consequência humana sem impor uma punição moral automática. [U28–U36, D004, R07–R09]

O exemplo deixa em aberto quando o jogador descobriria o que aconteceu, se chegaria a descobrir e quais consequências contratuais se aplicariam. Também não determina uma escolha correta, um confronto obrigatório, recompensas ou o final da campanha. [O04, O07, D015]

## 6. O que ainda vai virar seção

Material já contado pelo autor que ainda não tem uma seção completa.

| Área | O que já existe | O que falta |
|---|---|---|
| Rotas e serviços | As paradas são principalmente estações e portos. As prioridades dos departamentos podem se opor: manutenção por perto ou um porto mais distante com armamento. [U38–U40] | Como a rota é decidida, o que se sabe antes, a rede de lugares e a economia. |
| História da nave e da tripulação | As decisões do antigo chefe do CDC levaram ao impacto que o matou e quase matou a comandante dos radares. Ela tem cicatrizes e guarda rancor do protagonista. [U37, F002] | As decisões exatas e como o rancor aparece e muda. |
| Estado inicial da nave | Uma nave grande, com muito poder de fogo, começa com avarias graves e sistemas INOP à espera de reparo. [F002] | Quais sistemas, o que já funciona, a ordem dos reparos e quem decide. |
| Tripulação | A equipe inicial, seus guias, os pilotos, a navegadora e os quatro donos aparecem em §1.2. [F002, SE-F003, SE-F010, SE-F029, item 155] | Relação entre engenheiro e mecânico, limites da delegação e interface com os auxiliares. |
| Organização da nave | A divisão provável da nave ampliada é de cinco decks de comando analógicos e dois digitais. Ver as referências em §1.4 e a intenção atual em §1.5. [F003–F004] | O09 permanece parcial. Os níveis físicos estão decididos. Faltam a diferença percebida pelo jogador e a ligação de cada deck de comando com as armas. |
| Automação e energia | O automático é o padrão, e intervir é opcional. Tudo em potência máxima pode comprometer os drives. A demanda cai quando o jogador troca de deck e não há inimigos naquele setor. [U16–U18] | O alcance exato, as prioridades e o que significa os drives colapsarem e voltarem. |
| Relatório da batalha de Luna | Em um momento calmo a bordo, o protagonista lê o relatório público da batalha de que só lembra pedaços. O autor vai escrever o texto. | O próprio [relatório](docs/relatorio-luna.md) e o momento da cena. |
| Escala extrema | Os combates acontecem a milhões de quilômetros, e o jogo provavelmente vai abstrair essas distâncias. A proposta antiga era um alcance de 150×R5. Naves distantes devem continuar importando, mesmo sem simulação completa. O disparo distante já tem [regra própria](#41-um-disparo-no-limite-do-alcance). [U03–U04, U07] | Onde cada faixa começa e o contrato técnico. |
| Combate e recursos | Um disparo na distância extrema pode gastar quase toda a reserva e ainda errar. Naves grandes e distantes podem lançar unidades menores ou enxames. Com a nave mais forte, todo combate ainda deixa danos mínimos, que [se acumulam](#24-como-a-informação-chega). [U01, U05–U06, U26–U28] | Custos finais, ajuste dos encontros e progressão. |
| Sistemas do laboratório | Transmissão automática, sobrecarga opcional, desgaste das engrenagens e a diferença entre desligar e desconectar o motor são intenções firmes. Resfriamento e recuo precisam ser conferidos nas fontes. [U19–U23, U51–U56] | O comportamento de cada revisão e a abstração final no jogo. |

## 7. O que falta formalizar

O [índice das perguntas](../gdd_wip.md#índice-das-perguntas) relaciona as decisões que ainda afetam a experiência do jogador. A base do mundo vem [primeiro](../gdd_wip.md#por-onde-começar). A abertura conhecida permite descrever a situação da tripulação enquanto O01-C continua pendente. A sucessão de contratos já pode ser documentada com O01-B em aberto. Esses dois pontos independem da existência de um final definitivo.

A [história de novembro](contexto.md#história) registra uma virada narrativa e separa o que sabem o capitão e o protagonista. A localização inferida ainda exige confirmação. A participação do jogador nesse momento e as consequências de longo prazo continuam em aberto. A virada não determina um final para a campanha.

Ainda faltam detalhes sobre instituições, personagens, circulação de informações, progressão e condições de conclusão ou fracasso. A rotina e a retomada no posto têm exemplos documentados em §2. Os demais limites de persistência, câmera, plataformas e duração da campanha continuam em aberto.

As referências V12 e V13 já ilustram a nave em 3D e sua planta. Um futuro diagrama dos setores usados pelo jogador depende da relação que o autor estabelecer em O09. O plano de ilustrações também inclui camadas de informação, rotas, jornada do jogador, escalas de representação e estados de configuração. Figuras novas devem distinguir elementos fornecidos pelo autor de explorações visuais propostas.

A [retomada por item](INDEX.md#retomada-por-item) registra o trabalho pendente. Este documento não espera o fim das perguntas: cada resposta entra aqui na [conciliação](../../doc_rules.md#keep-the-final-gdd-alive) seguinte.

## 8. Possíveis easter eggs

Ideias guardadas para o jogo, sem garantia de que serão implementadas ou farão parte da lore. Cada uma tem uma linha com a situação dela. Esta seção fica sempre no fim do documento.

### 8.1. The cake is a lie

**Situação na lore** · Ainda em decisão.

- **Onde aparece.** Durante o [tour opcional pela nave](#18-o-tamanho-da-nave-para-o-jogador), o jogador pode encontrar inscrições esculpidas nas paredes. Uma delas é “The cake is a lie”, uma referência a Portal.
- **O que significa na Lumen.** Em determinado período, os trabalhadores da manutenção tinham condições de trabalho injustas e equipamentos inadequados para os padrões da nave. Em vez de resolver isso, a corporação oferecia bolos e pequenas comemorações para motivá-los. Eles entendiam o gesto como uma afronta, e as inscrições registram essa indignação.
- **No fim do percurso.** Há um bolo de verdade. O capitão comenta pelo rádio, aproximadamente:

> “É de verdade, pode pegar. Tiveram boatos de que o pessoal da manutenção trazia bolos para comemorar aniversários mesmo durante o trabalho... mas nunca achei que eles tinham essa audácia.”

**O que é verdade.** O que está escrito nas paredes, ou em um caderno que alguém esqueceu na nave. O capitão só ouviu boatos, e boatos podem chegar distorcidos. Por isso a versão dele, com aniversários, não precisa bater com a das inscrições.

**A intenção.** São três camadas simultâneas. Quem conhece Portal reconhece a referência. Quem entende a história da Lumen vê o significado histórico e social das inscrições, contado pelo próprio ambiente. Por trás das duas está a crítica às empresas que trocam melhorias nas condições de trabalho por recompensas simbólicas.

**Quando aconteceu.** *Leitura editorial, a confirmar:* na primeira rodada de reparos, logo depois da compra, que foi a mais intensa e teve gente trabalhando [fora da citadel](#19-reparos-e-manutenção).

[Item 36](../gdd_wip.md#36-notas-livres-e-correções)
