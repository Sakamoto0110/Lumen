# Intermediates · índice dos agentes

[GDD final](gdd.md) · [Base do mundo](<../../WorldDocs/Base do Mundo.md>) · [Catálogo de naves](<../../WorldDocs/Catálogo de Naves.md>) · [Tamanhos das naves](<../../WorldDocs/Tamanhos das Naves.md>) · [Histórico por data e item](history.md) · [Caderno de autoria](../gdd_wip.md) · [Contexto de novembro](contexto.md) · [Acervo da nave](acervo.md) · [Ideias descartadas](descartadas.md)

A edição do autor fica em [gdd_wip.md](../gdd_wip.md). Os 23 arquivos abaixo permitem retomar edições comuns por assunto. Para cada `##appended`, seguir a [conciliação do documento inteiro](../../doc_rules.md#full-review-for-appended).

**Rodada de 31/12/2026** · 169 perguntas: as 134 originais e 35 novas sobre o mundo. A situação da pergunta pertence ao design. O estado da conciliação indica o trabalho documental. Um item pode estar conciliado e ainda precisar de uma resposta.

Ao concluir cada conciliação, atualizar [gdd.md](gdd.md), que cresce e muda conforme o autor preenche o caderno, e acrescentar uma entrada em [history.md](history.md), que só registra a data e o que foi alterado. Manter o trabalho em andamento em [Retomada por item](#retomada-por-item) até o fechamento.

O GDD final é o próprio [gdd.md](gdd.md), sempre atual. [Cada resposta entra nele](../../doc_rules.md#keep-the-final-gdd-alive) na rodada em que é conciliada. Usar Markdown para o Obsidian, com diagramas Mermaid quando ajudarem a explicar o design.

Antes de sugerir algo ao autor, conferir as [ideias descartadas](descartadas.md). Elas só voltam se ele pedir.

**À espera do autor** · O texto do [relatório da batalha de Luna](docs/relatorio-luna.md). Ele vai escrevê-lo à mão, sem IA, na [nota 6](../gdd_wip.md#6-o-relatório-da-batalha-de-luna) ou na conversa.

## Materiais e anexos

| Pasta | Conteúdo |
|---|---|
| [images](images/) | Imagens, ilustrações e capturas, em `atual` e `historico`. Os desenhos do autor sobre regras do jogo ficam em `autor`. |
| [blueprints](blueprints/) | Plantas, vistas técnicas e esquemas, em `atual` e `historico`. É o único lugar das plantas da Titan. |
| [models](models/) | Cópias dos modelos, em `atual` e `historico`. |
| [docs](docs/) | Registros por assunto. Outros arquivos podem ser vinculados a cada item conforme necessário. |
| [revisions](revisions/) | [Última versão conciliada](revisions/gdd_wip-base.txt), mantida pelos agentes para isolar cada alteração. A edição do autor continua em gdd_wip.md. |

O autor também pode soltar arquivos na raiz desta pasta. Havendo dúvida sobre qual artefato está sendo mencionado ou o que ele representa, registrar o caminho e conferir com o autor antes de associá-lo.

O [documento da Titan](<../../WorldDocs/Titan Class Design.md>), em `gdd/WorldDocs`, é a fonte da nave. O [acervo](acervo.md) diz o que é cada arquivo e de qual geração da Titan ele vem.

### Nave em 3D

| Artefato | Vínculo e limite |
|---|---|
| [V12 · perspectiva](images/atual/V12-nave-3d.png) | [F003](../gdd_wip.md#3-a-nave-em-3d) · Imagem do modelo em edição. Não mostra a câmera do jogo. |
| [V13 · planta](blueprints/atual/V13-vista-superior.png) | [F003](../gdd_wip.md#3-a-nave-em-3d) · Níveis e compartimentos representados em vista superior. A revisão de [F004](../gdd_wip.md#4-decks-de-comando) mantém a configuração de sete decks como provável. |

F003 e F004 são as notas 3 e 4 do caderno. SE-F003 e SE-F004 são de novembro. O [contexto](contexto.md#de-onde-veio) explica os códigos. As figuras não definem sozinhas a circulação, a disponibilidade inicial ou a relação entre o tipo de deck e a automação.

## Conciliação por assunto

Cada linha corresponde a um arquivo independente. O link *Detalhes* de cada item no caderno aponta para sua seção. Alterar apenas os grupos afetados. Registrar as pendências da rodada em [Retomada por item](#retomada-por-item).

| Itens | Registro intermediário | Situação dos itens | Conciliação |
|---|---|---|---|
| 135–169 | [Base do mundo](docs/135-169-world.md) | 11 resp. · 8 parc. · 16 ab. | Conciliado |
| 1–8 | [Abertura e primeiro contrato](docs/001-008-opening.md) | 3 resp. · 2 parc. · 1 ab. · 1 adiada · 1 registro | Conciliado |
| 9–14 | [Tripulação e cotidiano](docs/009-014-crew.md) | 3 resp. · 2 parc. · 1 ab. | Conciliado |
| 15–18 | [Titan e equipamentos](docs/015-018-titan.md) | 1 parc. · 3 ab. | Conciliado |
| 19–24 | [Contratos, portos e dinheiro](docs/019-024-contracts.md) | 1 resp. · 4 ab. · 1 adiada | Conciliado |
| 25–29 | [Universo, rotas e contatos](docs/025-029-universe.md) | 2 resp. · 1 parc. · 2 ab. | Conciliado |
| 30–32 | [História e consequências](docs/030-032-story.md) | 2 parc. · 1 ab. | Conciliado |
| 33–35 | [Experiência e PixieEngine](docs/033-035-experience.md) | 1 parc. · 1 ab. · 1 téc. | Conciliado |
| 36 | [Notas livres e correções](docs/036-notes.md) | 1 livre | Conciliado |
| 37–43 | [Abertura e missão](docs/037-043-mission.md) | 1 parc. · 6 ab. | Conciliado |
| 44–49 | [História da tripulação](docs/044-049-crew-history.md) | 2 resp. · 4 ab. | Conciliado |
| 50–58 | [Operação da nave](docs/050-058-ship.md) | 4 resp. · 2 parc. · 2 ab. · 1 adiada | Conciliado |
| 59–65 | [Contratos e custos](docs/059-065-settlement.md) | 2 parc. · 5 ab. | Item 60 em revisão |
| 66–73 | [Instituições e viagens](docs/066-073-institutions.md) | 1 resp. · 2 parc. · 4 ab. · 1 registro | Conciliado |
| 74–77 | [Narrativa e repercussões](docs/074-077-aftermath.md) | 1 resp. · 2 parc. · 1 ab. | Conciliado |
| 78–80 | [Interface e edição](docs/078-080-interface.md) | 1 parc. · 1 ab. · 1 cond. | Conciliado |
| 81–88 | [Primeira viagem](docs/081-088-first-trip.md) | 1 parc. · 7 ab. | Conciliado |
| 89–95 | [Convívio e responsabilidades](docs/089-095-life-aboard.md) | 1 resp. · 1 parc. · 5 ab. | Conciliado |
| 96–104 | [Equipamentos e limites](docs/096-104-equipment.md) | 5 parc. · 4 ab. | Conciliado |
| 105–111 | [Pagamentos e serviços](docs/105-111-payments.md) | 1 parc. · 5 ab. · 1 cond. | Conciliado |
| 112–120 | [Comércio e comunicação](docs/112-120-trade.md) | 3 resp. · 5 parc. · 1 ab. | Conciliado |
| 121–127 | [Perspectiva dos personagens](docs/121-127-perspectives.md) | 2 resp. · 3 parc. · 2 ab. | Conciliado |
| 128–134 | [Escopo da engine](docs/128-134-engine.md) | 2 parc. · 5 ab. | Conciliado |

## Retomada por item

**Uma ocorrência de `##appended` por rodada de conciliação.** Registrar apenas a posição das demais como **A conciliar**. Partir da [última versão conciliada](revisions/gdd_wip-base.txt) e incorporar à leitura apenas a alteração ativa, inclusive quando estiver em uma resposta antiga. Em caso de interrupção, retomar a mesma ocorrência.

Conferir o documento inteiro nessa versão de trabalho. Registrar o que mudou, as causas e o contexto sustentados pelo texto, as fontes e as pendências. Verificar os registros e salvar a nova base sem incluir alterações pendentes. Marcar **Conciliado** e encerrar a rodada. Só na próxima rodada carregar esse resultado e interpretar a tag seguinte. Preservar as tags do autor e revisar novamente um trecho marcado se ele mudar.

**Divergências entre tags.** Durante cada rodada, anotar a divergência provisória e a fonte sem interromper a sequência. Ao concluir e salvar as rodadas relacionadas, [comparar os resultados](../../doc_rules.md#confirm-only-residual-contradictions). Se o contexto resolver a diferença, registrar a explicação. Se a contradição persistir, marcar o ponto **A confirmar** e gerar uma pergunta específica ligada aos dois trechos. Se já houver uma pergunta em destaque, guardar a nova aqui até a vez dela.

**Próxima sessão · [Item 60](../gdd_wip.md#60-informações-sobre-a-carga-antes-da-partida), escala de risco.** O autor pediu em 19/12/2026 para revisar essa mensagem com calma. Começar por ela, com o [rascunho do GDD](gdd.md#26-o-risco-de-um-trecho). Depois da revisão, levar o que ele confirmar para as seções 2.4 e 2.5 do GDD, a base do mundo e os itens 28 e 113.

**A conciliar · [Nota 5](../gdd_wip.md#5-outras-ideias), contratos e prólogo.** O autor deixou um brief em 19/12/2026 e quer mudar bastante os dois. O texto está só no caderno, e a [base de comparação](revisions/gdd_wip-base.txt) ainda não o tem. Nada foi levado para o GDD. Antes de conciliar, ouvir o resto da ideia. Pontos que o brief deve mexer:

| Assunto | O que está escrito hoje | Onde |
|---|---|---|
| Porto do começo | Grande porto que instala armamento pesado. O brief fala em porto de manutenção, sem comércio e sem contratos. | [GDD 1.3](gdd.md#13-a-chegada-à-titan), [153](../gdd_wip.md#153-quem-manda-no-porto-do-começo) |
| Abertura | A navegadora recebe o protagonista, e o capitão o espera no CDC. Desde 23/12/2026 há uma ideia ainda não decidida: lembranças do ataque a Luna, que cortam para a assinatura do contrato com o capitão. | [8](../gdd_wip.md#8-controle-antes-do-cdc), [GDD 1.3](gdd.md#13-a-chegada-à-titan) |
| Primeira entrega | A corporação testa a nave com um contrato logo no começo. | [GDD 2.2](gdd.md#22-a-primeira-entrega) |
| Ofertas | Surgem no fim de cada contrato e são apresentadas no café da manhã. O brief diz que nem sempre haverá contrato. | [GDD 2](gdd.md#2-continuidade-entre-contratos), [23](../gdd_wip.md#23-critérios-para-as-ofertas) |
| Capitão | Escolhido a dedo pela corporação. O brief diz que ele discorda dela e pode saquear civis sem contar à tripulação. | [161](../gdd_wip.md#161-o-capitão-e-a-corporação), [162](../gdd_wip.md#162-o-que-cada-oficial-quer-e-esconde) |
| Dinheiro | O brief diz que os gastos de manutenção são da tripulação e faz disso o motivo das missões por fora. Desde 25/12/2026, a corporação paga a manutenção e uma porcentagem dos reparos com uma parte do contrato. O que sobra para a tripulação continua pouco. A empresa já faz muita coisa pela tripulação, e elas só compensam o resto. | [GDD 3](gdd.md#3-comando-contratos-e-responsabilidade), [45](../gdd_wip.md#45-por-que-os-fundadores-compraram-a-titan) |
| Quem identifica | O jogador pede a identificação no CDC. O brief diz que a coordenadora do radar localiza, identifica e repassa, e que muda o resultado por ordem direta do capitão. Ele não mandou mentir para o jogador. Ela não conta porque ninguém pediu que o informasse e porque é leal ao capitão. Se o jogador questionar, ela mente por lealdade. Ela também não sabe o motivo da ordem: o alvo pode ser um inimigo disfarçado de aliado, e o ataque seria legítimo. Todos são leais ao capitão, e o jogador só fica com o tempo. | [GDD 4](gdd.md#4-contatos-e-julgamento), [46](../gdd_wip.md#46-como-muda-a-relação-com-a-comandante-dos-radares) |
| Manifesto | O relay da escolta não revela o manifesto. O brief fala em atacar cargueiros com carga clandestina quando der para ler o manifesto. | [GDD 4](gdd.md#4-contatos-e-julgamento), [70](../gdd_wip.md#70-o-que-o-relay-da-escolta-revela) |

**19/12/2026 · Os outros itens, de 1 a 169, estão conciliados com as fontes disponíveis.** Não há anexos a identificar. As perguntas abertas permanecem no caderno.

**A confirmar · Item 155, a história da tripulação.** Conciliado em 23/12, 28/12 e 31/12/2026. O que resta não impede o uso da resposta. O destaque 4.1 continua ativo no caderno, então nenhuma pergunta nova foi destacada lá.

| Ponto | O que está em dúvida | Onde |
|---|---|---|
| Os anos | O ano em que o jogo começa e os da grande guerra são sugestão do agente. As idades e os cinco anos de Lumen foram decididos em 31/12/2026. | [155](../gdd_wip.md#155-como-a-titan-foi-comprada), [164](../gdd_wip.md#164-o-que-todo-mundo-lembra) |
| O inimigo de 2489 | O autor aceita o Império se o combate for do lado da Terra oposto a Luna. Não disse que é ele. | [155](../gdd_wip.md#155-como-a-titan-foi-comprada) |
| O que ele precisa aprender | A torreta dele em Luna já era analógica. A empresa quer tempo para treiná-lo no equipamento analógico da Lumen. Falta dizer o que muda de uma para o outro. | [155](../gdd_wip.md#155-como-a-titan-foi-comprada) |

**Pontas soltas do mundo.** Quatro pontos decididos que não fecham entre si estão na [base do mundo](<../../WorldDocs/Base do Mundo.md#pontas-soltas>), cada um com a pergunta que o resolve.

**A confirmar com o autor.** A pergunta 4.1 está em destaque. Estas aguardam a vez, uma de cada vez:

| Assunto | O que não bate | Pergunta | Itens |
|---|---|---|---|
| Os sete decks de comando | A [nota 4](../gdd_wip.md#4-decks-de-comando) prevê cinco analógicos e dois digitais “no fundo”. As armas da Titan somam sete postos: dois na frente, dois laterais, o canhão de cima e dois atrás. | Os sete decks são esses postos, com os dois de trás digitais? Os trilhos da ponte, de 23/12/2026, ligam os mesmos sete lugares. | [15](../gdd_wip.md#15-ligação-física-entre-decks-e-níveis), [nota 4.1](../gdd_wip.md#4-decks-de-comando) |
| Megacanhão da frente | A [nota 4](../gdd_wip.md#4-decks-de-comando) fala em um megacanhão na frente. A nave tem armas da frente e o canhão de cima. | O megacanhão é o canhão de cima? | [15](../gdd_wip.md#15-ligação-física-entre-decks-e-níveis) |
| Salvage | O autor fala em território inimigo. As regiões trocam de dono no jogo, e o mesmo destroço mudaria de situação. | O crime olha para o território ou para a bandeira do destroço? | [146](../gdd_wip.md#146-quem-faz-valer-a-lei-interplanetária) |
| Transponders falsos | Só mudam o tipo da nave. Os de alto nível, das elites da Federação, tinham mais alcance no registro antigo. | Eles também só mudam o tipo? | [26](../gdd_wip.md#26-critérios-por-trás-das-classes-de-nave), [71](../gdd_wip.md#71-evidências-conflitantes-sobre-um-contato) |
| Os planetas externos | São neutros, mas a Federação é o alvo de todas as superpotências. | Eles são a exceção? | [144](../gdd_wip.md#144-as-grandes-potências) |
| A Raptor | É uma variante da Titan, mas nave stealth tem outro casco. | Ela ainda é uma variante? | [151](../gdd_wip.md#151-quem-usa-as-raptors) |
| Marte hoje | Na grande guerra, ainda não tinha atmosfera. | Como está a terraformação? | [164](../gdd_wip.md#164-o-que-todo-mundo-lembra) |
| A época dos bolos | O agente leu que foi na primeira rodada de reparos. O autor não disse. Só importa se o [easter egg](gdd.md#81-the-cake-is-a-lie) entrar na lore. | Foi nessa época? | [36](../gdd_wip.md#36-notas-livres-e-correções) |

Ao interromper uma rodada, acrescentar uma linha por conjunto afetado. Usar data, número do item, link da entrada, último trecho conferido, destino pendente e próxima ação. Atualizar a situação do grupo acima. Quem retoma começa pelas linhas pendentes, confere a contribuição atual e registra o que concluiu. Não é preciso fechar as perguntas de design para encerrar a leitura.
