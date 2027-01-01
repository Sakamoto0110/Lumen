# Ideias descartadas

[GDD final](gdd.md) · [Índice](INDEX.md) · [Histórico](history.md) · [Caderno do autor](../gdd_wip.md) · [Documento da Titan](<../../WorldDocs/Titan Class Design.md>)

Ideias que já foram consideradas e saíram do jogo, com o motivo de cada uma e o que ficou no lugar. A página existe para ninguém reabrir sem querer uma discussão encerrada. Só o autor reabre uma delas.

Cada ideia tem uma origem:

- **Do autor** · Ele pensou nela e depois mudou, ou descartou ao explicar a regra.
- **Do agente** · Era sugestão ou leitura de um agente, e o autor corrigiu ou um teste derrubou.
- **Do simulador** · É como o código funciona hoje, e a regra nova pede outra coisa.
- **Do registro antigo** · Estava escrita no documento da Titan ou em uma proposta da nave.

Quando nenhuma origem aparece, ninguém chegou a propor a ideia: o autor já a excluiu ao dar a regra. Quando ele não disse o motivo, o texto avisa. As palavras originais dele estão no caderno.

## O que não está descartado

Estas ideias são vizinhas das descartadas, mas continuam vivas:

- **O globo de tiro.** O autor vai testar. O que mudou foi o tamanho, o lugar dele e o jeito de a cadeira chegar lá. Desde 30/12/2026, são dois, um em cima de cada console. [Ponte](<../../WorldDocs/Titan Class Design.md#the-owners-idea-a-console-that-turns-and-a-globe>)
- **A arma traseira igual à de cima** e o meio do casco um pouco mais alto. O autor está avaliando. [Casco](gdd.md#45-os-painéis-do-casco)
- **A simulação de impacto.** Falta decidir como funciona.
- **A escada diagonal da ponte.** Continua, ao lado dos anéis. As escadas verticais nos cantos são o caminho rápido, e não a única subida. [A ponte, andar por andar](gdd.md#110-a-ponte-andar-por-andar)
- **O tour pela nave em tamanho real.** O autor trouxe a ideia em 27/12/2026, como algo opcional. O que caiu foi fazer o interior inteiro assim no jogo normal. [O tamanho da nave](gdd.md#18-o-tamanho-da-nave-para-o-jogador)
- **Vários motores a bordo.** O jogador vai querer guardar mais de um. O que caiu foi só a divisão em motores de torque e de rotação.

## Torreta e energia

### Capacitores alimentando o motor da torreta

- **A ideia** · Do agente. A injeção de energia do motor sairia de um banco de capacitores.
- **Por que saiu** · Um capacitor solta a energia de uma vez. Isso serve para um disparo, mas o motor precisa de corrente durante o giro inteiro.
- **No lugar** · A corrente vem do reator, passa pelos distribuidores da nave e por um conversor na torreta. Os capacitores ficam para as armas. [Montar a torreta](gdd.md#43-montar-a-torreta) · [Resposta do autor](../gdd_wip.md#57-o-que-as-melhorias-da-torreta-permitem-ajustar)

### Overload como mais potência no motor

- **A ideia** · Do simulador. O Overload multiplica a potência do motor por 1,5.
- **Por que saiu** · Ele não ajuda na arrancada, que é quando a torreta mais precisa de força, e cobra caro em calor. Em um teste com o dobro do peso, um giro de 30° caiu de 11,8 para 10,9 segundos, com sete vezes mais calor.
- **No lugar** · Dois controles separados. A “fuel” injection age no motor, como um afterburner. O overload destrava a transmissão, e só assim ela aceita injeções ainda maiores. Para o autor, ele é, no fundo, um sistema de segurança. [Montar a torreta](gdd.md#43-montar-a-torreta)

### Transmissão que limita a força sem se desgastar

- **A ideia** · Do simulador. Um motor forte demais é segurado pela transmissão, e nada acontece com ela.
- **Por que saiu** · Montar errado não teria preço: bastaria pôr sempre o motor mais forte.
- **No lugar** · Carga demais limita a força **e** desgasta a transmissão. Uma sem suporte a overload desconecta sozinha acima de um limiar. [Montar a torreta](gdd.md#43-montar-a-torreta)

O preço de montar errado é uma leitura editorial. O autor deu a regra, sem explicar o motivo.

### Desconectar a transmissão e soltar o freio

- **A ideia** · Do simulador. Sem transmissão, o freio também para de agir.
- **Por que saiu** · A torreta giraria sozinha por quase 9 minutos. Além disso, o freio é hidráulico, e a energia serve para mantê-lo **solto**. Sem ela, nada o segura.
- **No lugar** · Se a transmissão falhar, o freio cai com força máxima no turntable e para a torreta por fricção, em poucos segundos. [Montar a torreta](gdd.md#43-montar-a-torreta)

### Motores de torque e motores de rotação

- **A ideia** · Do agente. Haveria dois tipos opostos de motor: um para arrancar com peso, outro para giros longos.
- **Por que saiu** · O teste derrubou. A transmissão tem marchas, e com elas o motor mais forte ganha tanto no giro curto quanto no longo. A escolha entre os dois tipos seria falsa.
- **No lugar** · Ainda em aberto. Para valer a pena guardar vários motores, a diferença precisa vir de outro lugar, como calor, consumo, peso ou barulho. [Montar a torreta](gdd.md#43-montar-a-torreta)

### Canhões principais em hardpoints

- **A ideia** · Do registro antigo. Eles seriam instalados como as outras armas da nave.
- **Por que saiu** · O autor quer a torreta principal montada por partes. O que decide se um canhão serve é a composição inteira, e não um encaixe único.
- **No lugar** · Encaixam em motores. O motor precisa combinar com a transmissão, e os dois com a junção do turntable. [Resposta do autor](../gdd_wip.md#37-equipamento-inicial-ainda-a-identificar)

As outras armas continuam em hardpoints.

### Pedir ao engenheiro a energia da injeção

- **A ideia** · Do agente. Injeções altas passariam pelo engenheiro, que poderia recusar. Isso criaria uma cena tensa no meio do combate.
- **Por que saiu** · Quem precisa da injeção já está em uma situação séria demais, e não haveria tempo de pedir permissão.
- **No lugar** · O próprio CDC decide quanto injetar e responde pelo que acontece com o reator. [Quando o reator passa do limite](gdd.md#44-quando-o-reator-passa-do-limite)

O engenheiro ainda pode recusar outros pedidos de energia, quando a reserva está perto do nível crítico.

### Reator que derrete ou explode

- **A ideia** · O risco clássico de forçar um reator.
- **Por que saiu** · O autor descartou ao explicar a regra: forçar o reator só o afoga. A física concorda. Um reator de fusão forçado além do limite perde a reação e apaga.
- **No lugar** · A nave vai perdendo sistemas por etapas, até o desligamento total. O castigo é ficar às escuras no meio de um combate. [Quando o reator passa do limite](gdd.md#44-quando-o-reator-passa-do-limite)

### Reator que nunca desliga

- **A ideia** · Do registro antigo da Titan. Como religar a frio é perigoso, o reator só ficaria no mínimo.
- **Por que saiu** · O autor criou dois casos em que ele desliga: superaquecimento e um stealth mais profundo.
- **No lugar** · No dia a dia ele continua só no mínimo. Com a nave preparada, a partida a frio vai de 0 a 100% em 0,01 segundo, junto com os cinco drives. [Energia e calor](<../../WorldDocs/Titan Class Design.md#power-propulsion-and-heat>)

### Baterias da nave pagando a partida a frio

- **A ideia** · Do agente. As baterias da nave guardariam a energia para religar o reator.
- **Por que saiu** · O autor deu ao reator as próprias baterias. Com as da nave, um combate longo poderia deixá-la sem energia para religar. Essa consequência é uma leitura editorial.
- **No lugar** · As baterias internas servem só para isso e fazem parte do reator, e nada consegue drená-las. [Resposta do autor](../gdd_wip.md#50-prioridade-quando-falta-energia-elétrica)

## Casco, armas e nave

### Simular a blindagem reativa explosiva

- **A ideia** · Reproduzir a defesa da vida real contra munição antiblindagem, em que a placa explode para fora.
- **Por que saiu** · O autor prefere simplificar, por conveniência, a simular a peça de verdade.
- **No lugar** · A proteção contra esse tipo de munição é um atributo do painel, ao lado de HP, bloqueio, stealth e absorção de calor. [Os painéis do casco](gdd.md#45-os-painéis-do-casco)

### Blindagem com o peso real do aço

- **A ideia** · Calcular o peso das placas como na vida real.
- **Por que saiu** · A nave ficaria imóvel. Com aço maciço em só 10% da espessura desenhada, ela já ganharia uns 850 milhões de toneladas.
- **No lugar** · Ligas diferentes, até inventadas, com o peso muito reduzido. As placas mais grossas cabem no espaço que já existe. [O que é fixo e o que é instalado](<../../WorldDocs/Titan Class Design.md#what-is-fixed-and-what-is-installed>)

### Hardpoint vazio esperando o canhão de cima

- **A ideia** · No começo do jogo, o lugar do canhão já apareceria, só que sem a arma.
- **Por que saiu** · Essa arma precisa cortar o casco. Um encaixe pronto não combina com uma nave que ainda não tem o corte.
- **No lugar** · No começo há só um painel fechado, sem arma e sem hardpoint. [Os painéis do casco](gdd.md#45-os-painéis-do-casco)

Vale só para o canhão de cima. Outros hardpoints, como os dos interceptadores, começam vazios mesmo.

### Tiro que atravessa o casco e mata tripulantes

- **A ideia** · Um tiro que perfura a nave poderia matar quem está dentro.
- **Por que saiu** · Conveniência. Um tiro perdido poderia matar por acaso um personagem importante, como o capitão.
- **No lugar** · O tiro corta linhas de energia e danifica, desabilita ou destrói módulos inteiros. Se estiver alinhado com um tripulante, é destruído antes de chegar nele. [Os painéis do casco](gdd.md#45-os-painéis-do-casco)

A tripulação ainda pode se ferir, com os estilhaços de uma salva de alto calibre. O autor também não descartou a morte de alguém em um momento específico da história, desde que não seja por azar. A regra é interna, e o jogo não a conta ao jogador. Por isso ela não contradiz a história do antigo chefe do CDC, morto por um tiro em [Júpiter](<../../WorldDocs/Base do Mundo.md#o-acidente-em-júpiter>).

### Um deck novo para a arma traseira

- **A ideia** · Ganhar um deck inteiro de altura para caber uma segunda arma como a de cima.
- **Por que saiu** · O autor não quer outro deck. Ele pensa em uma elevação leve do casco.
- **No lugar** · A elevação ainda está em avaliação. No estudo, uns 40 metros a mais na traseira bastam. A altura de um deck é 154 metros. [O que é fixo e o que é instalado](<../../WorldDocs/Titan Class Design.md#what-is-fixed-and-what-is-installed>)

### Uma torreta de trás em cada lado

- **A ideia** · Do autor, em 29/12/2026. A Titan teria três torretas de cada lado e oito canhões balísticos no total.
- **Por que saiu** · Em um engajamento, a nave só precisa alinhar as da frente e as centrais. A planta também não tinha essas duas, e uma igual à da frente só caberia mudando os depósitos de munição dos PDCs.
- **No lugar** · Os seis canhões da geração 2.7: duas torretas de cada lado e dois canhões em cima. A parte de trás continua só para defesa. [Os seis canhões](<../../WorldDocs/Titan Class Design.md#the-six-ballistic-cannons>)

### Armas em conjuntos de quatro ou mais hardpoints

- **A ideia** · Do autor, em 30/12/2026. Cada arma usaria um conjunto de três, quatro ou cinco hardpoints, e as duas de cima seriam exemplos de seis.
- **Por que saiu** · Sem ser em triângulo, a arma não tem como se recolher.
- **No lugar** · Ainda em estudo: armas de um hardpoint, de dois conectados ou de três em triângulo. [Hardpoints](<../../WorldDocs/Titan Class Design.md#hardpoints>)

### Canhões da frente de golpe único

- **A ideia** · Do registro antigo da nave. Os dois canhões da frente guardariam tudo para um tiro muito forte, com capacitores carregados, munição especial e um depósito pequeno.
- **Por que saiu** · O autor corrigiu em 30/12/2026: eles são mais fracos que a torreta central e servem para ampliar a cobertura. Sem eles, a nave não alcança nada à frente em médio e longo alcance.
- **No lugar** · Armas de cobertura, já instaladas no começo do jogo. O golpe único é função dos dois canhões de cima. [Papel das armas](<../../WorldDocs/Titan Class Design.md#weapon-roles-and-growth>)

### Canhão de cima com cano redondo, ou com trilhos finos em pé

- **A ideia** · Do agente, em duas tentativas. Primeiro um cano redondo, como o dos canhões da frente. Depois dois trilhos finos em pé, com as bobinas à mostra.
- **Por que saiu** · É um canhão eletromagnético, em que o projétil corre entre dois trilhos. Isso eliminou o cano redondo. A segunda tentativa não era a forma que o autor queria.
- **No lugar** · Dois canos mais largos do que altos, deitados lado a lado, com o projétil no meio e as bobinas escondidas dentro. [Geração 2.6](<../../WorldDocs/Titan Class Design.md#generation-26-access-lines-ammunition-and-pressure>)

### Monoprop nos thrusters

- **A ideia** · Do autor. Os thrusters queimariam monoprop, de tanques ao lado deles.
- **Por que saiu** · A conta não fechou. Um giro de 30° gastaria uns 190 milhões de toneladas, e os tanques desenhados durariam 3,7 segundos. O autor preferiu esquecer o monoprop a inventar um muito mais forte.
- **No lugar** · Cada thruster é um mini drive. Eles gastam muito mais energia, mas isso só pesa nos tiers altos, quando as manobras viram parte do jogo. [Manobras](<../../WorldDocs/Titan Class Design.md#maneuvering>)

### Recolher os bocais dos drives

- **A ideia** · Do registro antigo. Puxar os bocais para dentro do casco, para esconder a nave.
- **Por que saiu** · Poria uma junta móvel bem no caminho do empuxo, mexeria nas linhas geladas das bobinas e empurraria o bocal contra o drive. É delicado e perigoso demais.
- **No lugar** · Os bocais são fixos, dentro de recessos blindados. Com os drives desligados, um escudo traseiro desliza sobre eles. Só o escudo se move. [Energia e calor](<../../WorldDocs/Titan Class Design.md#power-propulsion-and-heat>)

### Interior da nave em tamanho real

- **A ideia** · Fazer os 10 km da nave com cômodos e corredores no tamanho de verdade.
- **Por que saiu** · A nave é absurdamente grande só para simular os sistemas: peso, distâncias, linhas e munição. O jogador não precisa andar por ela inteira.
- **No lugar** · Nos desenhos, o interior é esquemático. O espaço em que se anda é a [ponte do jogo](<../../WorldDocs/Titan Class Design.md#the-bridge-in-the-game>). Desde 27/12/2026, o autor também quer saídas da citadel e um [tour opcional na escala canônica](gdd.md#18-o-tamanho-da-nave-para-o-jogador). No resto do jogo, o espaço continua comprimido.

## Mira e sensores

### Três estados de contato

- **A ideia** · Do registro antigo. Um alvo passaria por detectado, rastreado e travado.
- **Por que saiu** · O autor separou ler o alvo de travar as armas nele. Na proposta, as duas coisas eram o mesmo passo.
- **No lugar** · Cinco ações separadas pelo autor. TRACK, INTERROGATE e STARE leem o alvo. LOCK TARGET e LOCK SOLUTION travam as armas. [Ler um alvo e travar as armas](gdd.md#42-ler-um-alvo-e-travar-as-armas)

### Todos os painéis passivos somando a leitura

- **A ideia** · Do registro antigo. Quanto mais painéis enxergassem o alvo, mais rápida seria a leitura.
- **Por que saiu** · A nave é coberta de sensores, e a leitura ficaria fácil demais.
- **No lugar** · Só painéis no mesmo ângulo podem acelerar a leitura. A nave ainda precisa acompanhar o movimento angular do alvo. [Ler um alvo e travar as armas](gdd.md#42-ler-um-alvo-e-travar-as-armas)

### LOCK no canhão de cima

- **A ideia** · Ele travaria no alvo como as outras armas.
- **Por que saiu** · Ela é hidráulica, e não elétrica, e não tem suporte a LOCK. O autor quer que usá-la seja bem diferente de usar as outras.
- **No lugar** · Mira manual, em um posto próprio, sobre a marca da solução de tiro. [De onde se controla cada arma](gdd.md#15-decks-de-comando)

### Mirar o canhão de cima no olho

- **A ideia** · Do agente. Sem LOCK, talvez a mira também dispensasse a solução de tiro.
- **Por que saiu** · É um canhão de longo alcance. O jogador não tem chance de ver nem um ponto do alvo na tela, então precisa da solução de tiro.
- **No lugar** · A solução aparece como uma marca, e o jogador leva a arma até ela com a mão. [Ler um alvo e travar as armas](gdd.md#42-ler-um-alvo-e-travar-as-armas)

## Ponte e consoles

### Ir até o canhão para assumir o controle manual

- **A ideia** · Uma das opções na conversa. No modo manual, o jogador sairia da ponte e subiria até a arma.
- **Por que saiu** · O canhão fica a uns 2 km da ponte. A viagem levaria minutos, no meio de um combate. O autor confirmou que não é preciso ir até o canhão para controlá-lo.
- **No lugar** · Um console no terceiro andar da ponte, só para isso, com dois assentos. Chega-se lá por uma escada vertical. [De onde se controla cada arma](gdd.md#15-decks-de-comando)

### A ponte dentro do CDC

- **A ideia** · Do autor, no mesmo dia. A sala de três andares seria o CDC, com a ponte dentro.
- **Por que saiu** · Ele percebeu que já tratava a sala inteira como se fosse a ponte.
- **No lugar** · A sala é a ponte, e o CDC é o andar do meio dela. Os arquivos do modelo ainda usam o nome antigo, `cdc_room`. [Ponte e CDC](gdd.md#16-o-que-já-está-decidido-sobre-a-titan)

### Virar a cadeira para trocar de lado

- **A ideia** · Do autor. Com o console no centro, girar a cadeira passaria das armas de um lado para as do outro.
- **Por que saiu** · Deu lugar a uma ideia mais nova dele, a do trilho. Ele não detalhou o motivo.
- **No lugar** · A cadeira corre em um trilho que atravessa a ponte, até um segundo console, espelhado. [Ponte e CDC](gdd.md#16-o-que-já-está-decidido-sobre-a-titan)

### Um globo de tiro no meio da ponte

- **A ideia** · Do autor, em 23/12/2026. Uma esfera só, no trilho, com uma conexão para cada console.
- **Por que saiu** · O autor preferiu globos menores, um para cada console. O meio da ponte ficou com a mesa do mapa.
- **No lugar** · Um globo em cima de cada console, no terceiro andar. [A ponte, andar por andar](gdd.md#110-a-ponte-andar-por-andar)

### O globo embaixo de cada console

- **A ideia** · Do autor, em 30/12/2026. A cadeira desceria do console para o primeiro andar.
- **Por que saiu** · Esse espaço ficou para o deck do motor de cada torreta, separado da engenharia geral.
- **No lugar** · O globo fica em cima, e a cadeira sobe até ele. [A ponte, andar por andar](gdd.md#110-a-ponte-andar-por-andar)

### Consoles virados para o meio da ponte

- **A ideia** · Do agente, na primeira sala do jogo. Cada console ficava em um balcão, de frente para o centro.
- **Por que saiu** · O console ficava entre a cadeira e o trilho que atravessa a sala. Os balcões também tapavam a vista do jogador para o primeiro andar.
- **No lugar** · Consoles na parede, virados para fora, cada um para a torreta que controla, e sem balcões. [A ponte, andar por andar](gdd.md#110-a-ponte-andar-por-andar)

### O console em U

- **A ideia** · De um agente. O Kestrel envolve a cadeira, com asas dos dois lados.
- **Por que saiu** · Para o autor, ele funciona, mas é redondo demais, desajeitado e tem controles que são de outros departamentos.
- **No lugar** · Um console reto, ou quase, com cadeira deslizante. O Kestrel continua no jogo até o novo existir. [Console](<../../WorldDocs/Titan Class Design.md#the-cdc-console>)

### A navegadora ao longo da parede

- **A ideia** · Do agente, nas plantas aprovadas em 30/12/2026. Um console reto, de quase 9 m, na parede direita.
- **Por que saiu** · Ao andar pela sala, o autor achou grande demais.
- **No lugar** · Um console menor, que dobra a quina de trás, com um bloco em cada parede. [A ponte, andar por andar](gdd.md#110-a-ponte-andar-por-andar)

### A navegadora e os radares no segundo andar

- **A ideia** · Do agente, no primeiro rascunho das plantas. As duas ficariam lado a lado, na frente da sala.
- **Por que saiu** · O autor as pôs no primeiro andar, com consoles grandes, em lados opostos.
- **No lugar** · Cada console do CDC vê a que está do outro lado. [A ponte, andar por andar](gdd.md#110-a-ponte-andar-por-andar)

### Duas pessoas só para a munição

- **A ideia** · Do autor, em 22/12/2026, sem decidir. Elas cuidariam da distribuição e da troca de tipo durante a luta.
- **Por que saiu** · A responsável pela logística já cuida da munição e não tinha um posto na ponte.
- **No lugar** · O posto da logística, ao lado do mapa. [A ponte, andar por andar](gdd.md#110-a-ponte-andar-por-andar)

### Briefing e registros no terceiro andar

- **A ideia** · Do agente. Assentos para a conversa depois do combate, um painel com os registros e, no segundo andar, um posto para as naves sem tripulação.
- **Por que saiu** · O autor deu o terceiro andar aos pilotos virtuais, que controlam essas naves.
- **No lugar** · Um grupo de pilotos para cada hangar. A mesa do mapa serve para as conversas. [A ponte, andar por andar](gdd.md#110-a-ponte-andar-por-andar)

### Um painel separado de capacitores e pressão

- **A ideia** · Do agente. Ele ficaria ao lado do posto de cada arma de cima.
- **Por que saiu** · O autor o quis dentro do console da própria arma.
- **No lugar** · Um console maior, com dois assentos. [A ponte, andar por andar](gdd.md#110-a-ponte-andar-por-andar)

### O capitão no centro do mapa

- **A ideia** · Do agente, ao desenhar o círculo que o autor pediu. O capitão ficaria no ponto que representa a Lumen, com os contatos em volta.
- **Por que saiu** · Para o autor, ele fica na beirada do círculo, e não plantado no meio.
- **No lugar** · Um anel de vidro em volta do mapa. [A ponte, andar por andar](gdd.md#110-a-ponte-andar-por-andar)

### Aviso de força G alta só por som

- **A ideia** · Do registro antigo da Titan. A nave avisaria de uma manobra extrema só com um alarme.
- **Por que saiu** · O autor pôs o aviso na iluminação da nave. Ele não detalhou o motivo, mas assim o aviso também funciona com o som desligado.
- **No lugar** · O alarme continua, e as luzes mostram o estado por cores. Todos fora da ponte ficam afivelados. [Resposta do autor](../gdd_wip.md#78-avisos-por-canais-diferentes)

### Alerta por cores que continua aceso no escuro

- **A ideia** · Do agente. Quando o reator cortasse as luzes, o alerta ficaria aceso, para não perder o aviso.
- **Por que saiu** · O próprio escuro já é o aviso. Se as luzes apagaram, a situação é crítica, e ninguém deve tirar o cinto.
- **No lugar** · O alerta apaga com o resto das luzes, aos 85% da temperatura do reator. [Quando o reator passa do limite](gdd.md#44-quando-o-reator-passa-do-limite)

### Moldura na janela do capitão

- **A ideia** · Do agente. A janela entre a sala do capitão e o CDC teria uma moldura.
- **Por que saiu** · O autor pediu sem moldura, e não detalhou o motivo.
- **No lugar** · Vidro liso, no máximo com uma borda mínima. [A ponte no jogo](<../../WorldDocs/Titan Class Design.md#the-bridge-in-the-game>)

### A sala secreta do capitão nas plantas

- **A ideia** · Do agente. Desenhar a sala nas plantas da nave, como qualquer outra.
- **Por que saiu** · Em uma planta, ela deixaria de ser secreta.
- **No lugar** · Ela existe só no texto da história. Nenhuma planta ou modelo pode mostrá-la. [De onde veio a tripulação](<../../WorldDocs/Base do Mundo.md#de-onde-veio-a-tripulação>)

## Mundo e história

### Simular as órbitas dos planetas

- **A ideia** · Do autor. Planetas e luas girariam de verdade no mapa.
- **Por que saiu** · O autor tentou resolver isso e viu o problema. O mapa das regiões giraria de um jeito, e os planetas de outro. Uma lua poderia trocar de facção só por causa da posição na órbita.
- **No lugar** · Planetas e luas ficam parados. [Resposta do autor](../gdd_wip.md#135-onde-e-quando-o-jogo-se-passa)

### Uma superpotência em Saturno

- **A ideia** · Do autor. Saturno teria a própria superpotência.
- **Por que saiu** · O sistema joviano cresceu, e as colônias dele se expandiram para lá.
- **No lugar** · As luas de Saturno fazem parte dos jovianos. É o melhor lugar que existe para mineração espacial. [As superpotências](<../../WorldDocs/Base do Mundo.md#as-superpotências>)

### Uma organização sem nome só para os mapas

- **A ideia** · Do autor. Uma organização neutra e sem nome faria os mapas e cuidaria dos sinalizadores, sem papel na história.
- **Por que saiu** · A aliança neutra já descobre e publica as melhores rotas. Seriam duas organizações neutras com trabalhos vizinhos.
- **No lugar** · É tudo a mesma aliança, e ela ganhou peso no mundo. [A frota neutra](<../../WorldDocs/Base do Mundo.md#a-frota-neutra>)

### Tempo de nave contra nave em um tiro contra uma estação

- **A ideia** · Do agente. Os 15 a 30 segundos de um disparo distante valeriam para qualquer alvo.
- **Por que saiu** · Uma estação é muito maior do que uma nave e quase não se move, então é outro tipo de tiro.
- **No lugar** · Esses tempos valem só de nave contra nave. [Um disparo no limite do alcance](gdd.md#41-um-disparo-no-limite-do-alcance)

### Estações comuns de 100 km

- **A ideia** · Do agente, que imaginou esse tamanho para uma estação comum.
- **Por que saiu** · O autor pensa muito maior. Uma estação precisa sustentar radiadores, comunicações e anéis.
- **No lugar** · Elas passam fácil de 500 a 1.500 km. Ainda assim não são megaestruturas, porque quase todo o volume é vazio. [Como é uma estação](<../../WorldDocs/Base do Mundo.md#como-é-uma-estação>)

### Roubar o segredo do drive dos planetas externos

- **A ideia** · Do agente. O segredo renderia roubos, sequestros, espionagem ou engenharia reversa.
- **Por que saiu** · Ninguém nunca tentou, por medo do potencial militar que eles podem esconder. E quase não há quem sequestrar: pouquíssimos engenheiros conhecem o segredo, e eles não saem da estação principal.
- **No lugar** · O mistério fica de pé. Todos veem o que eles construíram, e ninguém sabe explicar. [Planetas externos](<../../WorldDocs/Base do Mundo.md#planetas-externos>)

### O pedágio rastreando as naves

- **A ideia** · Do agente. A estação de comunicação de uma lua, o pedágio, seria quem segue as naves.
- **Por que saiu** · O autor separou as funções. Quem rastreia são relays pequenos demais para aparecer em qualquer radar.
- **No lugar** · O pedágio autoriza as armas da lua a atirar. Sem ele, ninguém autoriza. [Chegar perto de uma lua](<../../WorldDocs/Base do Mundo.md#chegar-perto-de-uma-lua>)

### Desfazer o banimento da lua de Júpiter

- **A ideia** · Do agente. Mais tarde no jogo, o protagonista usaria o que sabe dos protocolos de defesa para limpar o nome da nave naquela lua.
- **Por que saiu** · O autor decidiu que ele nunca acaba. O banimento foi o único jeito de a nave não ser banida da região inteira do planeta.
- **No lugar** · A lua é hostil para sempre, e é o único lugar que já começa assim. [O acidente em Júpiter](<../../WorldDocs/Base do Mundo.md#o-acidente-em-júpiter>)

### O protagonista no acidente de Júpiter

- **A ideia** · Do agente. O protagonista serviria justamente na lua que deu o tiro de aviso, ou teria autorizado esse tiro. O rancor da comandante dos radares ganharia um motivo pessoal.
- **Por que saiu** · Ele servia em Luna, e o acidente foi em Júpiter. O ferimento dele também vem de outro lugar: o ataque a Luna.
- **No lugar** · Ele chega à nave depois do acidente, para ocupar a vaga do chefe morto. [O ataque a Luna](<../../WorldDocs/Base do Mundo.md#o-ataque-a-luna>)

### O capitão escolhendo o protagonista

- **A ideia** · Do registro antigo. O capitão escolhe a tripulação principal, então teria escolhido também o protagonista.
- **Por que saiu** · O capitão não sabia praticamente nada sobre ele, e não gosta de ele ser de Luna.
- **No lugar** · A corporação viu o protagonista lutar e mexeu os pauzinhos para encaminhá-lo à Lumen. [O ataque a Luna](<../../WorldDocs/Base do Mundo.md#o-ataque-a-luna>)

### A corporação por trás da sabotagem em Luna

- **A ideia** · Do agente. Ela teria provocado o ataque, ou a sabotagem, para conseguir um atirador de torreta analógica.
- **Por que saiu** · O autor foi claro: ela não teve nada a ver com nenhum dos dois.
- **No lugar** · Uma nave dela, na [frota neutra](<../../WorldDocs/Base do Mundo.md#a-frota-neutra>), estava ali por acaso, e a corporação aproveitou o que viu. [O ataque a Luna](<../../WorldDocs/Base do Mundo.md#o-ataque-a-luna>)

### Duas pessoas na logística

- **A ideia** · Do autor. O trabalho seria dividido, para não sobrecarregar ninguém.
- **Por que saiu** · Dividir criaria um conflito que se repete, em que a logística sempre sai perdendo.
- **No lugar** · Uma pessoa só cuida de tudo. A antiga Logística 1 virou a navegadora. [Tripulação inicial](gdd.md#12-tripulação-inicial)

### Manutenção por conta da tripulação

- **A ideia** · Do autor, em novembro. A tripulação pagaria a manutenção com a parte dela do contrato.
- **Por que saiu** · O autor corrigiu ao explicar como o dinheiro se divide.
- **No lugar** · A corporação retém uma parte a mais de cada contrato e a investe na nave. A tripulação ainda paga parte dos reparos, as melhorias, as trocas de peças e a limpeza das marcas de combate. [Para onde vai o dinheiro](<../../WorldDocs/Base do Mundo.md#para-onde-vai-o-dinheiro-de-um-contrato>)

### Corporação pagando todos os reparos

- **A ideia** · Do autor, no mesmo dia. Qualquer dano seria por conta da corporação.
- **Por que saiu** · O jogador poderia abusar. Quase destruir a nave de propósito e ser sempre imprudente não custaria nada.
- **No lugar** · A corporação paga uma porcentagem, que depende de alguns fatores. Em troca, a parte dela aumenta um pouco, e a da manutenção varia mais, para baixo e para cima. [Para onde vai o dinheiro](<../../WorldDocs/Base do Mundo.md#para-onde-vai-o-dinheiro-de-um-contrato>)

### O capitão na grande guerra

- **A ideia** · Do autor. Ele teria largado o posto no começo da guerra entre Marte e a Federação.
- **Por que saiu** · O próprio autor viu que tinha misturado as duas histórias. A guerra vem antes dele. As datas também não fechavam: com a guerra em 2350, ele teria uns 200 anos no jogo.
- **No lugar** · Ele largou o posto em outro conflito. [De onde veio a tripulação](<../../WorldDocs/Base do Mundo.md#de-onde-veio-a-tripulação>)

### A primeira missão do almirante dando errado

- **A ideia** · Do autor, em 23/12/2026. A primeira e única missão dele no cargo teria sido um fracasso.
- **Por que saiu** · O autor preferiu que ele brilhasse primeiro. Não disse o motivo.
- **No lugar** · A primeira batalha foi perfeita, e a segunda o traumatizou. [De onde veio a tripulação](<../../WorldDocs/Base do Mundo.md#de-onde-veio-a-tripulação>)

### A Lumen na linha de frente

- **A ideia** · Do autor, no mesmo dia. A própria Lumen teria voltado da guerra com o casco furado.
- **Por que saiu** · Ele tinha se expressado errado. Falava da classe Titan.
- **No lugar** · Outras Titans lutaram ali, com um layout muito mais agressivo. A Lumen é da mesma classe e não estava entre elas. [A grande guerra](<../../WorldDocs/Base do Mundo.md#a-grande-guerra>)

### Os jovianos construindo as Titans

- **A ideia** · Do agente. Elas teriam saído de estaleiros na órbita de Ganimedes, feitas por mão de obra explorada.
- **Por que saiu** · O autor contou quem constrói as naves. Os jovianos em geral compram as deles.
- **No lugar** · Uma corporação que era a maior fabricante de naves de guerra e faliu. [Quem constrói as naves](<../../WorldDocs/Base do Mundo.md#quem-constrói-as-naves>)

### A navegadora expulsa por causa do capitão

- **A ideia** · Do agente. A Federação a teria expulsado para enterrar a história do almirante.
- **Por que saiu** · O autor deu o motivo de verdade.
- **No lugar** · Ela desobedeceu uma ordem direta em um acidente, salvou quatro das seis pessoas a bordo, e o regulamento manda expulsar. [De onde veio a tripulação](<../../WorldDocs/Base do Mundo.md#de-onde-veio-a-tripulação>)

### A Titan acima de todas as naves militares grandes

- **A ideia** · Do registro antigo. Ela ficava entre as capital ships e as megaships, com só as flagships acima em poder de fogo.
- **Por que saiu** · O autor pôs os encouraçados acima dela. Não disse o motivo.
- **No lugar** · A Titan fica abaixo dos encouraçados nesta geração, e os tamanhos dos dois podem se cruzar. [Como as naves são classificadas](<../../WorldDocs/Base do Mundo.md#como-as-naves-são-classificadas>)

### Naves heavy do mesmo tamanho

- **A ideia** · Do agente. Uma heavy teria o casco da versão normal, com mais blindagem e armas maiores.
- **Por que saiu** · O autor explicou o que ela é: uma nave que passou do tamanho da classe por causa dos requisitos.
- **No lugar** · Ela é maior e mantém o propósito da classe, com muito mais blindagem e poder de fogo. [Como as naves são classificadas](<../../WorldDocs/Base do Mundo.md#como-as-naves-são-classificadas>)

### Quinze anos de Lumen

- **A ideia** · Do autor, desde novembro. A tripulação estava na nave há quinze anos: dez até a inspeção, contando o ano de treino, e cinco com escutas. O trio tinha levado mais de uma década para se reunir depois da expulsão.
- **Por que saiu** · O autor quer mortes escolhidas de antemão na história, sem que a perda de alguém pese demais.
- **No lugar** · Cinco anos de nave, todos dez anos mais novos, e uns seis anos entre a expulsão e a compra. [As datas da tripulação](<../../WorldDocs/Base do Mundo.md#as-datas-da-tripulação>)
