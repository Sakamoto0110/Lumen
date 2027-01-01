# Contexto do jogo

[Caderno do autor](../gdd_wip.md) · [GDD final](gdd.md) · [Índice](INDEX.md)

O que o autor contou até novembro de 2026 sobre tripulação, rotina, contratos, universo e história, reescrito e reunido por assunto. Serve de apoio para ler e responder o caderno.

**Este material é antigo.** Ele é anterior ao projeto da Titan, aos modelos da nave e à passagem para 3D.

- Para a nave, os decks e o 3D, valem o [documento da Titan](<../../WorldDocs/Titan Class Design.md>) e as [notas de dezembro](../gdd_wip.md#3-a-nave-em-3d).
- Para o mundo, vale a [base do mundo](<../../WorldDocs/Base do Mundo.md>), que partiu daqui.
- No resto, se o caderno disser algo diferente, vale o caderno.
- O que está sem ressalva foi afirmado pelo autor na época. As ideias não fechadas vêm marcadas como **intenção** ou **em dúvida**.
- As perguntas ficam no caderno. Aqui há só o link para o item.
- A seção [História](#história) tem spoilers.

## Premissa

O jogo é uma operação de escolta espacial corporativa. O autor o descreve como a versão espacial de Barotrauma, com intensidade muito maior. O jogador chefia o CDC da nave, sem pilotá-la. The Expanse é uma inspiração. O universo é próprio.

A empresa escolta e transporta bens de alto valor: produtos, pessoas e cargas ilegais. O jogador decide com informação incompleta, depende de outras pessoas e opera uma nave que já tem tripulação, história e problemas.

O protagonista foi piloto de combate e operou o CDC de uma base em Luna. Conhece armamento. O que é novo para ele é o espaço profundo.

*Fontes: U01, U08, U37–U40, N23-01.*

## Tripulação

| Quem | O que faz | Como é |
|---|---|---|
| Capitão | Recebe os contratos, reúne os chefes, pilota e responde pelo resultado. | Amigável, profissional e frio quando necessário. Guia o jogador no começo. |
| Comandante dos radares | Opera os radares do CDC. | Quase morreu no incidente anterior. Tem cicatrizes no rosto e rancor do cargo que o jogador assume. |
| Engenheiro | Decide sobre energia e pode recusar pedidos do CDC. | Responde “não” com expressão impassível. |
| Mecânico | Cuida dos sistemas mecânicos. | Neutro. Se é outra pessoa ou o próprio engenheiro está em aberto no [item 44](../gdd_wip.md#44-responsabilidades-do-engenheiro-e-do-mecânico). |
| Logística 1 | Comida e suprimentos médicos. | Jovem, animada e entusiasmada. Também guia o jogador no começo. |
| Logística 2 | Munição, combustível, fluido de resfriamento e peças para reparo em voo. | Centrada, objetiva e séria. |

O capitão, a Logística 1 e o engenheiro compraram a Titan juntos quinze anos antes do começo do jogo e a melhoraram aos poucos. A tripulação paga a manutenção e o reabastecimento, e as pessoas se tratam como família. Desde 25/12/2026, quem paga a manutenção e uma porcentagem dos reparos é a corporação, no [item 109](../gdd_wip.md#109-remuneração-dos-coproprietários-e-dos-oficiais). O “mais novo” está a bordo há quatro anos. Não se sabe quem é, nem se a expressão fala de idade ou de tempo de casa.

**Os capitães são escolhidos a dedo pela corporação.** Ela precisa de gente experiente, que não fale sobre operações ilegais e que destrua a nave escoltada se for preciso. Na hora H são frios e calculistas. Fora dela têm personalidade, humor e vínculos. A empresa não quer um psicopata no cargo.

**Todos sentem o peso.** Os veteranos também ficam perturbados com decisões extremas, menos que o protagonista, para quem tudo é novo. O capitão é o mais acostumado e sabe que os outros não estão.

*Fontes: F002, SE-F003, SE-F010, U29–U33, U37–U39, N23-07.*

### Autoridade

O capitão dá ao CDC autoridade total para disparar e fica com a responsabilidade final. Ele não julga nem pune decisões erradas. No máximo dá apoio moral e sugere mais cuidado.

Um contrato pode limitar essa liberdade, por exemplo com “não atacar a menos que seja atacado”. O que conta como ataque está em aberto no [item 28](../gdd_wip.md#28-o-que-conta-como-agressão).

Para escolher a rota, o capitão reúne os chefes, e cada um puxa para o seu lado. O mecânico pode preferir um porto pequeno e próximo para fazer manutenção. O CDC pode preferir arriscar ir mais longe, até um porto maior que também tenha armamento. O capitão só costuma ouvir uma sugestão baseada no que já aconteceu, no [item 22](../gdd_wip.md#22-influência-do-cdc-na-escolha-de-rotas).

*Fontes: U34–U36, U40, N23-07.*

### Auxiliares

Em novembro, o limite era de quinze pessoas, com cerca de metade como ajudantes do elenco principal. Esse limite não vale mais. Em 19/12/2026, o autor deixou o tamanho da tripulação em aberto, como no documento da Titan.

Um auxiliar pode receber uma tarefa com fim definido. O exemplo do autor é vigiar um motor instável e ajustá-lo para não superaquecer. A tarefa termina quando o motor volta a ficar estável.

*Fontes: N23-05, SE-F029, SE-F030.*

## Rotina a bordo

Sem dia e noite, a tripulação conta o tempo em ciclos para não perder a sanidade. O tempo entre postos também é medido em ciclos.

```mermaid
flowchart LR
    A[Café da manhã] --> B[Trabalho] --> C[Tempo livre] --> D[Trabalho] --> E[Dormir]
```

*As cinco etapas de um ciclo. Fonte: N23-08.*

- **Trabalho tranquilo:** calibrar sensores e torretas, conferir suprimentos e munição, fazer tarefas.
- **Tempo livre:** conversar com NPCs, se exercitar, cuidar de si.
- **Emergência:** o jogador vai ao CDC ver qual é o problema. O que acontece com a atividade interrompida está no [item 10](../gdd_wip.md#10-uma-rotina-interrompida-por-um-alerta).
- **Combate:** em geral acontece entre os ciclos. Um engajamento repentino pode interromper qualquer ciclo, menos o primeiro.

**O café da manhã é uma regra do capitão.** É um momento sagrado para conversar com calma sobre problemas pessoais e necessidades da nave. Quando não há missão, é ali que os contratos novos são apresentados. O jogador pode faltar, mas perde reputação, principalmente com o capitão. Se faltar no dia da apresentação, um contrato é escolhido automaticamente.

**Um trauma extremo pode bloquear a opção de ir ao café** por no máximo dois ciclos. O capitão acaba tentando conversar. O limite é da opção, não do sofrimento. Um erro comum de operação não chega a esse ponto, e nem a destruição acidental de uma nave civil.

*Fontes: N23-08 a N23-10, SE-F024, SE-F026 a SE-F028.*

## A abertura

### Estado inicial

Um contrato recente deu errado. As decisões do antigo chefe do CDC levaram a um impacto de alta velocidade no próprio CDC. Ele morreu. A nave ficou com avarias graves, sistemas comprometidos e outros inoperantes à espera de reparo.

A Titan é feita para ter muito poder de fogo, mas chega ao jogador com um canhão básico. Foi o que a tripulação conseguiu pagar e instalar rápido para voltar a ser autorizada a fazer contratos pequenos.

*Fontes: F002, SE-F003, SE-F004.*

### O porto inicial

A Titan está em um grande porto perto de uma lua, um dos poucos capazes de consertar uma nave desse tamanho com esse nível de avaria. O porto instala armamento pesado. Ao redor há milhares de microportos espaciais para testar armas, e a lua tem assentamentos feitos para testes de tiro.

*Fonte: SE-F003.*

### A chegada

A ordem das apresentações é provisória.

1. A Logística 1 recebe o protagonista, indica o caminho do CDC e vai avisar o capitão.
2. No CDC, ele conhece a comandante dos radares, o engenheiro e a Logística 2. O rancor da comandante já aparece. A equipe pergunta sobre o passado dele para conhecê-lo e medir sua capacidade.
3. A equipe apresenta o painel rapidamente, só com as particularidades desta nave.
4. O capitão chega e dá as boas-vindas. Valoriza a experiência na base em Luna e não conta exatamente o que aconteceu no incidente.
5. O capitão leva a nave a uma área de testes de tiro.

Há uma fala do capitão já imaginada, em tom de brincadeira: dizem “interplanetário”, mas quase nunca se passa por planetas, a maior parte das paradas é em estações e grandes portos. Perto de luas e planetas, porém, “nunca abaixe a guarda”.

Quando o controle passa ao jogador está adiado no [item 8](../gdd_wip.md#8-controle-antes-do-cdc). Em novembro, o autor temia que a chegada em 2D ficasse parecida demais com um point-and-click.

*Fontes: SE-F003, SE-F005, U38.*

### O campo de tiro

O exercício ensina três coisas: como o motor responde a um pedido de rotação, que vários sistemas dividem a mesma energia e como o calor se comporta. O equipamento está em [O canhão inicial](#o-canhão-inicial).

*Fontes: SE-F006 a SE-F009.*

## O primeiro contrato

A corporação testa se a Titan está pronta para voltar ao trabalho. O serviço é levar suprimentos de A para B.

| Trecho | O que acontece |
|---|---|
| A até o posto 1, três ciclos | O jogador aprende os ciclos e lida com o calor só com o dissipador básico. |
| Posto 1 | Uma missão obrigatória contra piratas. Ao aceitar, a tripulação já recebe o módulo de resfriamento ativo. |
| Posto 1 até o posto 2, três ciclos | O [desvio contra os piratas](#o-desvio-contra-os-piratas). |
| Posto 2 | Segunda parada antes do trecho final. |
| Posto 2 até B, duração em aberto | Inimigos mais fortes tornam o resfriamento necessário. O encontro é administrável e ensina a usar o módulo. |
| Entrega em B | O jogador aprende a repor combustível e munição. |

Os postos têm combustível, munição quando há estoque, lore opcional e missões pelo caminho. Uma partida retomada em um posto volta com os valores salvos, inclusive o combustível já reposto.

Outros contratos podem durar mais ciclos.

*Fontes: SE-F009 a SE-F018, SE-F024, SE-F025.*

### O desvio contra os piratas

Um grupo de piratas amadores montou um pequeno posto perto da rota de carga e ataca cargueiros valiosos. Para o porto, é um incômodo menor. O objetivo é destruir o posto e todas as naves do grupo, em um desvio curto.

O capitão tem coordenadas aproximadas. O radar acaba captando as naves, e os transponders delas são parecidos, mas não iguais.

*Fontes: SE-F014, SE-F015, SE-F023.*

## Contratos

Ao fim de cada contrato surgem outros, e mudam as relações com facções e entre NPCs. Melhorias, reparos e reabastecimento acontecem durante os contratos. O autor não sabe se o jogo teria um final de verdade.

O que define quais ofertas aparecem está no [item 23](../gdd_wip.md#23-critérios-para-as-ofertas), e o que acontece com um trabalho abandonado, no [item 24](../gdd_wip.md#24-encerrar-um-trabalho-antes-da-hora).

*Fontes: F001, N23-09, SE-F028.*

### Duas entregas na mesma lua

É um exemplo do autor, não uma missão fechada. O capitão apresenta dois contratos e reúne a equipe para escolher:

- armamento militar de alto nível para um posto que está conquistando uma lua;
- equipamentos médicos e suprimentos para o posto que resiste a essa conquista, na mesma lua.

Grandes corporações querem que uma entrega chegue e que a outra seja destruída. Longe das rotas comerciais e sabendo o que carrega, o jogador tem razão para temer qualquer contato no radar. Isso não prova que o contato é hostil. Se ele destruir uma nave inocente, não há punição mecânica. O capitão o conforta, e esse apoio aumenta o peso na consciência.

*Fontes: U28 a U31.*

### Dinheiro

Os clientes pagam muito bem, e os custos também são altos. O valor bruto é dividido nesta ordem:

1. Parte da corporação
2. Efeitos colaterais e contratempos
3. Manutenção da nave
4. Reabastecimento de operação, como combustível e munição
5. Provisões, como água e comida
6. Melhorias da nave
7. Pagamentos a terceiros
8. Remuneração dos oficiais

Descontados os dois primeiros, a tripulação pode equilibrar o resto, e essas escolhas afetam as relações entre NPCs.

**Em dúvida:** quem decide sobre o que sobra. O autor cogita que dependa do contrato, com sorte nos casos muito ambíguos e uma explicação convencional que faça o resultado parecer proposital. [Item 19](../gdd_wip.md#19-autoridade-sobre-o-saldo-restante).

*Fontes: SE-F010, SE-F011.*

## Universo

### Zonas e leis

| Zona | Como é |
|---|---|
| De facções | Território de uma facção. |
| De corporações | Parecida com a de facções, mas a lei interplanetária não pode intervir. |
| Corredores e zonas comerciais | Muito comércio e fiscalização frequente de manifestos. |
| Zona negra | Fora do alcance dos sinalizadores. Pode ter rotas mais rápidas, com muita pirataria, tráfico ilegal e patrulhas. |
| Zona preta | Terra de ninguém, muito além de sinais. Qualquer sinal pode ser uma ameaça. A entrada de patrulhas é proibida pelo perigo. As que aparecem estão em investigações excepcionais, sem registro oficial. |

O transporte mais ilegal não passa perto das rotas comerciais, e alguns contratos recomendam evitá-las. Com carga confidencial, uma verificação de manifesto vira abordagem e combate, e as autoridades têm a vantagem do primeiro tiro.

*Fontes: U39, N23-12.*

### Classes de nave

| Classe | Como é |
|---|---|
| Capital ships | Ficam abaixo das Titans e das Raptors. Desde 28/12/2026, os encouraçados ficam acima da Titan. |
| Titans | A classe da nave do jogador. Ver o [documento da Titan](<../../WorldDocs/Titan Class Design.md#class>). |
| Raptors | Variante stealth, muito mais rápida, em geral com uma única arma. Podem ficar fora do radar até engajar. |
| Flagships | Plataformas militares de última geração, com mais poder de fogo que Titans e Raptors. |
| Megaships | Em geral só têm armas de defesa. |

*Fonte: N23-11.*

### Rotas e portos

As missões usam nós. A maior parte das paradas é em estações e grandes portos, e cada porto oferece serviços diferentes.

Chegar perto de luas e planetas é sempre um risco. As defesas lançam barragens eletromagnéticas e muitas ogivas, boa parte falsas, para saturar o radar.

*Fontes: U38 a U40.*

## A nave

A estrutura, as armas, os decks, as câmeras e os sensores estão no [documento da Titan](<../../WorldDocs/Titan Class Design.md>). O que segue são ideias antigas sobre a operação, que os itens do caderno ainda citam. **Confirmar com a nave atual antes de usar.**

**Manobras.** O piloto pode fazer manobras de força G alta para fugir de mísseis ou de disparos próximos. Se o aviso for ignorado, canhões podem ser danificados ou destruídos. O que o CDC pode fazer durante o aviso está no [item 16](../gdd_wip.md#16-resposta-a-um-aviso-de-força-g-alta).

*Fonte: N23-06.*

### O canhão inicial

É formado por base, motor, turntable e um barrel. O gerador do começo é mais fraco que os usados nos testes do autor, e a transmissão é ruim.

- O jogador define o RPM desejado e liga ou desliga o controlador de rotação.
- Mesmo com o controlador ligado, o motor pode entrar em sobrecarga no uso normal, e isso é frequente.
- Com o controlador desligado, a rotação é só manual.
- O calor sai por um dissipador básico.

*Fontes: SE-F003, SE-F004, SE-F006 a SE-F009.*

### Energia

Tudo tem modo automático, e o jogador intervém se quiser. A demanda cai sozinha quando ele troca de deck e não há inimigos naquele setor. Se todas as torretas forem para potência máxima, “até o drive da nave colapsa”. O que isso significa no jogo está no [item 51](../gdd_wip.md#51-o-que-acontece-com-os-drives-sob-a-demanda-dos-decks).

*Fontes: U16 a U18.*

### Resfriamento

O primeiro módulo ativo tem dois ajustes: **força**, que é quanto fluido circula, e **prioridade**, que escolhe entre motor, turntable e barrel. O fluido é ilimitado por enquanto. O próprio jogo faz a instalação. Redistribuir o fluxo não é função desse módulo.

**Em dúvida:** como mostrar a falta de resfriamento. As opções são luzes tipo botão, piscando ou totalmente acesas, e uma vista térmica que divida o painel com o radar. [Item 1](../gdd_wip.md#1-indicação-do-resfriamento-no-encontro-final).

**Para depois:** fluido limitado, mais controles e instalação feita pelo jogador.

*Fontes: SE-F012 a SE-F022.*

### Vistas do console

**Intenção:** separar as vistas térmica, estrutural e de desgaste. O que cada uma deve esclarecer está no [item 98](../gdd_wip.md#98-vistas-térmica-estrutural-e-de-desgaste).

*Fontes: N23-03, SE-F020.*

## Contatos e identificação

Quatro coisas separadas, que o jogador não deve confundir:

1. **Detectar:** há algo ali. Cargueiros são grandes o suficiente para o lidar e o radar captarem, mas isso não diz quem são.
2. **Mirar:** escolher uma referência para a arma.
3. **Identificar:** tentar um handshake com o transponder. Não funciona na distância extrema.
4. **Julgar se é hostil:** depende do contexto e das regras do contrato.

O autor usou “target lock” tanto para mirar quanto para identificar. Desde 23/12/2026, são cinco ações com nome próprio, no [GDD 4.2](gdd.md#42-ler-um-alvo-e-travar-as-armas).

**O relay da escolta é um ponto fraco.** Quem tenta identificar a nave protegida passa primeiro pela Titan. Como o relay está ligado ao transponder da outra nave, a resposta revela o tipo de nave escoltada. O manifesto de carga não é revelado.

**Transponders falsos existem.** Cópias comuns são fáceis de perceber. As de alto nível são raríssimas, só as elites da Federação conseguem fabricar, e os piratas que as têm costumam ter marinha própria. A nave pode até ser legítima, com uma afiliação falsa no registro. Desde 28/12/2026, um transponder falso só consegue mudar o tipo da nave, e não a [classe nem o rating](<../../WorldDocs/Base do Mundo.md#como-as-naves-são-classificadas>).

**Quem se aproxima primeiro é tratado como inimigo.** Isso vale para os dois lados. Falta conciliar essa regra com a ideia de que um contato distante não prova hostilidade. [Item 28](../gdd_wip.md#28-o-que-conta-como-agressão).

*Fontes: U07 a U10, U25, U28.*

## Escala e distância

As maiores naves são lentas, ficam muito longe e podem soltar enxames de naves menores. Não são hostis só por existir. É a ideia que deu origem ao jogo: uma nave enorme no limite do sensor, sem saber quem é, e uma decisão a tomar.

- Um disparo no limite do alcance gasta quase toda a energia e é praticamente único. Pode errar, porque o alvo percebe o tiro e ainda consegue desviar.
- **Intenção:** encontros com uma unidade muito resistente e muitas menores, vindas de uma ou duas direções.
- **Intenção:** muito longe, uma nave deixa de ser simulada por inteiro, mas continua a existir e a importar.

As faixas de radar e os números de alcance do laboratório em 2D ficaram de fora.

*Fontes: U01, U03 a U07, U14, U26 a U28.*

## História

Contém spoilers. Há três acontecimentos, com funções diferentes:

| Acontecimento | Função |
|---|---|
| O impacto no CDC | Passado recente. Explica a vaga, as avarias e o rancor. Foi um tiro de aviso de uma lua de Júpiter, depois que o antigo chefe atirou por engano na estação dela. Os detalhes estão no [item 126](../gdd_wip.md#126-o-que-levou-ao-incidente-fatal-do-antecessor). |
| A destruição de uma nave não hostil | Exemplo do peso de errar sem ter certeza. |
| A virada | Marca a passagem para uma fase muito mais sombria. |

### A virada

Uma patrulha de segurança do mais alto nível faz contato a cerca de 1 milhão de unidades. O capitão sabe o que a nave escoltada carrega, por causa dos seus vínculos com a empresa, e não por ter o manifesto. Ele ordena destruir a nave escoltada e preparar a destruição da patrulha.

A escoltada está muito perto. Ela se parte ao meio e, antes de explodir, revela que levava seres humanos clandestinamente.

O capitão tem dois objetivos com a patrulha: eliminar testemunhas e explicar a perda como um disparo perdido que a Titan não conseguiu interceptar. Não está dito se isso funciona.

**O julgamento moral fica em aberto de propósito.** Para o protagonista pode ter sido uma atrocidade, mas a empresa e o universo ainda não são conhecidos o bastante. O lugar provável é uma zona preta, o que o autor sugeriu sem confirmar.

*Fontes: N23-13 a N23-15.*

### Quem sabe o quê

| Quem | O que sabe | Em aberto |
|---|---|---|
| Capitão | O que a nave levava. Dá a ordem e tem a versão que pretende contar. | Quanto mais ele sabe. |
| Patrulha | Fez contato. | O que investigava e o que chegou a comunicar. |
| Protagonista | Vê a revelação, que pode causar o bloqueio do café. | O que sabia antes e o que podia fazer. [Item 31](../gdd_wip.md#31-o-que-o-jogador-pode-fazer-no-ponto-de-virada). |
| Outros tripulantes | Também se abalam. | Quem viu o quê. [Item 30](../gdd_wip.md#30-quem-fica-sabendo-do-quê-depois-de-um-incidente). |
| Quem recebe o relato | A versão do capitão. | Quem é e se acredita. [Item 77](../gdd_wip.md#77-quem-ouve-o-relato-do-incidente-com-a-patrulha). |

## O que mudou desde novembro

Se um trecho acima discordar desta tabela, vale a tabela. O [documento da Titan](<../../WorldDocs/Titan Class Design.md>) já decidiu assuntos que o caderno perguntava. Com o ok do autor, em 19/12/2026, o que está decidido lá foi levado aos itens, com a marca **Já decidido na Titan**. As respostas do autor não mudaram. O tamanho da tripulação ficou em aberto, por decisão do autor na mesma data.

| Assunto | O que vale hoje, no documento da Titan | O que o material antigo dizia | Itens |
|---|---|---|---|
| Quem manobra | Um piloto, por ordem do capitão, que pode recusar pedidos do CDC. Desde 23/12/2026. | “O comandante pilota”, sem dizer se era o capitão. | [16](../gdd_wip.md#16-resposta-a-um-aviso-de-força-g-alta) |
| Interior da nave | No começo, o personagem só anda pelos módulos perto do CDC. | Dependia de um 3D que ainda não existia. | [8](../gdd_wip.md#8-controle-antes-do-cdc), [130](../gdd_wip.md#130-o-que-um-interior-percorrível-exigiria) |
| Vista externa | O CDC não tem janelas. Só se vê o exterior por câmeras físicas escolhidas no console. | Uma câmera em perspectiva, em discussão. | [33](../gdd_wip.md#33-o-que-a-câmera-da-torreta-precisa-mostrar) |
| Stealth | O casco tem painéis facetados stealth, e todas as armas se recolhem, inclusive o canhão de cima. | A Titan não era stealth, mas sumia do radar com facilidade. | [69](../gdd_wip.md#69-quando-a-titan-some-do-radar) |
| Analógico | A nave é de uma geração anterior, e sua arma principal é uma torreta analógica. | Não havia essa distinção. | [Nota 4.1](../gdd_wip.md#4-decks-de-comando) |
| Hangares | Quatro, com naves sem tripulação. | Só a posição, no meio da nave. | [58](../gdd_wip.md#58-o-papel-do-cdc-em-um-lançamento-do-hangar) |
| Linhas entre módulos | Duas ou três rotas, para que um impacto não corte todas. | Redundância só como direção. | [55](../gdd_wip.md#55-consequências-entre-módulos), [56](../gdd_wip.md#56-uso-de-um-sistema-reserva) |
| Quem comprou a Titan | O capitão, o piloto, o engenheiro e a navegadora. [Resposta de 23/12/2026](../gdd_wip.md#155-como-a-titan-foi-comprada) | O capitão, a Logística 1 e o engenheiro. | [155](../gdd_wip.md#155-como-a-titan-foi-comprada) |
| Tempo na Titan | Cinco anos, desde 31/12/2026. “O mais novo” está a bordo há um. | Quinze anos, e quatro para “o mais novo”. | [155](../gdd_wip.md#155-como-a-titan-foi-comprada) |
| Logística 1 | Virou a navegadora. A antiga Logística 2 cuida de tudo, também da comida e dos suprimentos médicos. | Cuidava da comida e dos suprimentos médicos. | [160](../gdd_wip.md#160-a-idade-da-logística-1) |
| Tamanho da tripulação | Em aberto. | No máximo quinze pessoas. | [12](../gdd_wip.md#12-demais-detalhes-do-elenco), [92](../gdd_wip.md#92-duas-tarefas-para-um-só-tripulante) |

## De onde veio

O material original é o pacote `Weapons-Lab_Astra_Handoff`, que fica fora do repositório por decisão do autor. Os registros por assunto ainda citam os códigos dele:

| Código | O que é |
|---|---|
| U01 a U56 | Falas do autor na primeira conversa, em `DECLARACOES_DO_AUTOR.md`. |
| N23 | Adendo do autor de 23/11/2026. |
| SE-F | Respostas do autor entre 23 e 26/11/2026, no registro do caderno de novembro. |
| F001 a F004 | Notas 1 a 4 do caderno atual. |
| D, R, X, O, Q | Decisões, relações, divergências e perguntas numeradas pelos agentes. |
| N seguido de dois dígitos | Os nós dos diagramas do GDD. |
| V12, V13 | A [imagem](images/atual/V12-nave-3d.png) e a [planta](blueprints/atual/V13-vista-superior.png) da nave. |

Ficaram de fora o layout antigo da nave e seus decks, as regras do laboratório em 2D, a avaliação da PixieEngine, os roteiros de planejamento e o histórico de sessões.
