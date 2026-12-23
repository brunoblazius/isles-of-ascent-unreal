# Interface

Todas as telas do jogo (Inventário, Fabricação manual, bancadas — Bancada, Curtume, Carpintaria, Tear, Estaleiro,
Fogueira —, Baú/porão do barco, Árvore de Evolução e Construção) usam a mesma moldura, feita em C++.

## Identidade visual

- **Moldura** (`IoAUI::MakeFrame`): painel verde-floresta com borda dourada fina e ramos nos quatro cantos
  (`T_UI_Canto`), cabeçalho com ícone, título, linha e a tecla que fecha ("TAB Fechar", "B Fechar"...).
- **Fundo**: o jogo atrás fica escurecido e desfocado (`UBackgroundBlur`).
- **Cores** (`IoAUIStyle.h`): texto marfim, dourado para ações e seleção, vermelho suave para o que falta.
- **Abertura**: a moldura aparece em 0,2 s (opacidade e escala de 96% a 100%).
- **Resolução**: a moldura fica no tamanho próprio e só encolhe quando a tela é pequena (`UScaleBox`, só para baixo).
  Com a escala de DPI padrão do Unreal, 1366x768 e 1920x1080 dão cerca de 1920x1080 unidades; a maior tela
  (Árvore de Evolução) pede 1648x948.
- **Peças reutilizáveis**: `MakeSectionHeader`, `MakeGoldButton`, `MakeTab`, `MakeDivider`, `MakeFooter`,
  `MakeItemTooltip` e a célula de item `UIoAItemSlotWidget` (ícone, quantidade no canto, contorno dourado ao passar
  o mouse, dica com nome, tipo, descrição e atributos, clique, clique direito, arrastar e soltar).

## Inventário (TAB)

- Mochila à esquerda (4x4, "13 / 16" no cabeçalho); personagem 3D no centro do equipamento, ao vivo.
- Encaixes: Cabeça, Luvas e Pernas à esquerda; Torso, Cinto, Pés e Mão à direita.
- Clique: usa (comer, beber, posicionar, vestir). Clique direito: vestir ou tirar. Arrastar: reorganiza a mochila,
  veste ao soltar no encaixe certo, tira ao soltar o que está vestido na mochila.

### Jogar itens no chão

- **Q** com o mouse sobre um item da mochila joga **1**; **Shift+Q** joga a **pilha toda**.
- **Arrastar para fora do painel** joga a pilha (ou a peça equipada).
- Ferramentas e armas ficam no chão como elas mesmas; o resto vira uma **trouxa** de pano (`SM_Trouxa`). Pilhas iguais a
  menos de 1 m se juntam enquanto couberem no limite de empilhamento.
- **E** pega de volta, só o que couber; o resto fica no chão. Qualquer jogador pode pegar.
- No mar o item boia, e dentro de um barco ele vai junto. Nada some com o tempo, e tudo é salvo com o mundo
  (`Drops` em `IoASaveGame`; saves antigos abrem sem itens no chão).
- Código: `IoADroppedItem`, `Server_DropBagSlot`, `Server_DropEquipped`, `Server_PickUpDrop`. Modelos gerados por
  `blender/scripts/itens_trouxa_corda.py`.

## Bancadas (E) e fabricação manual (B)

Três colunas: receitas (com abas Todas / Ferramentas / Roupas / Materiais e rolagem), a receita escolhida
(ingredientes "tem / precisa", em vermelho o que falta, quantidade com − + Máx, botão Fabricar e o motivo quando não
dá) e, só nas bancadas, a **saída** da bancada.

- **Cada bancada tem o seu inventário** (`UIoAStorageComponent`, 9 espaços; `Storage->Capacity` no Blueprint).
  Duas bancadas do mesmo tipo não dividem nada.
- O resultado vai para a saída da bancada, nunca direto para a mochila; fechar a tela não perde nada.
- Fabricar é tudo ou nada: sem espaço na saída para o resultado inteiro, ou sem os materiais, nada é gasto.
- "Recolher tudo" leva só o que cabe na mochila; o resto fica. Clique num item leva aquele item; arrastar um item até
  "Solte aqui: mochila" faz o mesmo.
- Desmontar uma bancada com itens: tudo vai para a mochila antes; se não couber, a bancada não é desmontada.
- A fabricação manual (B) continua mandando o resultado para a mochila.
- O save guarda a saída de cada bancada; saves antigos carregam com as saídas vazias.

## Baú

Baú e mochila lado a lado ("15 / 24" e "15 / 16"). Clique passa o item para o outro lado; arrastar também, e dentro
da mochila reorganiza.

## Árvore de Evolução (K)

Tela quase cheia (sobra uma margem de 40 por 22 unidades), com o mesmo quadro dos outros menus. **K** abre e fecha; **F** fecha; **ESC** fecha primeiro o cartão fixado e, se não houver, a tela.

- **Cabeçalho fixo:** título, ★ Conhecimento disponível, F Fechar, abas das eras (I Pedra e Pano, II Couro, III Fibra e Osso, IV Metal Recuperado) com linha dourada na era aberta e cadeado nas eras ainda fechadas, e o campo de busca.
- **Árvore:** cresce da esquerda para a direita. Cada tecnologia fica uma coluna à direita do seu pré-requisito mais distante na mesma era. As tecnologias ficam em faixas (ramos) empilhadas na mesma área:
  Ferramentas, Armas e caça, Vestuário e armaduras, Construção, Bancadas e produção, Materiais, Sobrevivência.
  O ramo vem do campo **TreeBranch** da receita (só visual, não muda regra nenhuma). Em *Auto*, ele sai dos dados: peça construída → Construção (estações → Bancadas, barcos, cama e coletor de chuva → Sobrevivência), comida e bebida → Sobrevivência, e o resto pela seção da receita (Clothing → Vestuário, Material → Materiais, Tool → Ferramentas). Porrete, Lança, Arco e Flecha estão marcados como Armas.
  Muitos filhos sem descendentes (as peças de palha) ficam em grade de 3 linhas, em colunas seguidas.
- **Nó:** quadrado de 100 com o ícone do item, nome embaixo e selo no canto. Desbloqueado: fundo verde e check. Disponível: fundo dourado escuro com borda dourada. Bloqueado: fundo escuro, ícone cinza (material `M_UI_IconeBloqueado`) e cadeado. Selecionado: borda dourada clara e brilho (`T_UI_Brilho`).
- **Conexões:** desenhadas numa camada atrás dos nós, com cantos arredondados e seta na ponta. Passam pelos vãos entre colunas e linhas, nunca sobre um nó ou nome. Douradas quando o pré-requisito já está desbloqueado; discretas quando não. Escolher uma tecnologia destaca todo o caminho de pré-requisitos dela (diretos e indiretos). Pré-requisitos de outra era aparecem só no cartão.
- **Cartão:** ao passar o mouse sobre uma tecnologia aparece um cartão ao lado (vira para a esquerda perto da borda). Mostra nome, ramo e era, descrição, utilidade (dano, fome, sede, rendimento, o que ela libera), pré-requisitos (verde = cumprido, vermelho = falta), estação, custo e o botão **Desbloquear** (ou o motivo de não poder). Clicar fixa o cartão; ele não some enquanto o mouse vai do nó até ele (0,3 s de folga).
- **Navegação:** segurar o botão esquerdo no fundo e arrastar; roda do mouse aproxima e afasta em torno do cursor (40% a 180%), com movimento suave e limites para a árvore não sumir. Rodapé: legenda à esquerda; − / % / + e o botão de centralizar (árvore inteira na tela) à direita. Cada era lembra a própria posição e zoom; ao abrir pela primeira vez, a era aparece com a largura encaixada a partir do topo.
- **Busca:** acha pelo nome, sem diferenciar acento ou maiúscula, em todas as eras. Vai para a era certa, centraliza, seleciona e destaca o caminho. Enter passa para o próximo resultado.
- **Animações:** a era entra com fade; o nó cresce um pouco sob o mouse; ao desbloquear, o nó pulsa, os caminhos que saem dele acendem do começo ao fim (0,7 s) e toca `S_Construir` baixinho.
- **Desempenho:** os nós são montados só ao trocar de era; quando o inventário muda, só os estados, os pontos e as conexões são atualizados. Os nós não têm Tick; só a área da árvore anima, e só enquanto algo está se mexendo.

## Construção (martelo, botão direito)

- Abas **Palha**, **Madeira** e **Outros**. Uma aba só some quando não há nada dela desbloqueado nem na mochila.
- Peças da mochila e construções com material aparecem claras: um clique escolhe a peça para colocar.
- Peças desbloqueadas que são feitas numa estação (o kit de madeira, na Bancada de Carpintaria) aparecem **apagadas** enquanto não há nenhuma na mochila, com a estação e os materiais. Clicar nelas só mostra, no rodapé do painel, onde fazer.
- **Desmontar** vem antes das peças apagadas, para ficar sempre à vista.

## Código

| Arquivo | Papel |
|---|---|
| `IoAUIStyle.h/.cpp` | Cores e peças visuais |
| `IoAScreenWidget` | Base das telas: fundo desfocado, escala, animação (`SetScreenFrame`, `MakeSlot`) |
| `IoAItemSlotWidget` | Célula de item e `UIoAItemDragOp` (arrastar) |
| `IoAStorageComponent` | Inventário de cada bancada (lógica, replicado) |
| `IoAInventoryComponent` | `RequestCraft(Receita, Quantidade, Bancada)`, `CanCraftAt`, `RequestStationTake(All)`, `RequestMoveBagSlot` |
| `IoATechTreeWidget` | Árvore de Evolução: `UIoATechNode` (nó), `UIoATechLinks` (conexões), `UIoATechView` (arrastar e zoom), `UIoATechPopup` (cartão). |
