# Roupas

Peças de roupa ficam em encaixes (Torso, Legs, Feet, Hands). Cada peça é uma malha com esqueleto própria
(`Gear_*` no `BP_ThirdPersonCharacter`) que copia a pose do corpo. Um morph `Fit_*` no corpo recolhe a pele
para baixo da peça, e `bHidesTorsoSkin` esconde a seção do tronco (índice 1) com `M_Hidden`.

## Couro leve (era II)

Referência: `SourceArt/Characters/Reference/REF_Outfit_Couro*.png` (frente, costas e lado).
Fabricadas no **Curtume**.

| Peça | Encaixe | Receita | Conhecimento | Pré-requisitos |
|---|---|---|---|---|
| Colete de Couro (com camisa azul-petróleo) | Torso | 3 Couro, 2 Tecido, 1 Corda | 2 | Curtume, Camisa de Pano |
| Calça com Joelheiras | Legs | 2 Couro, 3 Tecido | 2 | Curtume, Bermuda de Pano |
| Botas de Couro | Feet | 2 Couro, 1 Corda | 2 | Curtume, Sandália de Pano |
| Braçadeiras de Couro | Hands | 1 Couro, 1 Corda | 1 | Curtume |

Modeladas a partir do próprio corpo em `blender/Personagens_Estilizados.blend` (`CL3_*`): cada peça é a região do
corpo coberta por ela na referência, afastada da pele (camisa 4 mm, colete 11 mm, calça 7–18 mm, botas até 2,4 cm,
braçadeiras 9 mm) e com espessura. Os pesos dos ossos são os do corpo, então a roupa acompanha a animação.
As cores foram projetadas das três vistas da referência (o corpo do jogo encaixa na silhueta delas com os braços
abaixados 30°) e corrigidas para a luz amarelada do jogo. Os morphs `Fit_*_Couro` recolhem a pele 4–16 mm por baixo
de cada peça.

Acabamento das bordas e superfície:
- Camisa, colete e calça partem de uma cópia **alisada** do corpo (os músculos e a virilha são preenchidos), para
  o tecido não marcar a anatomia.
- O contorno de cada peça é cortado **no meio das arestas** por um campo suavizado (não por faces inteiras), e
  a barra da camisa, as mangas, a barra do colete e o topo das botas por planos retos: sem bordas serrilhadas.
- O colete tem a abertura em V até o primeiro cordão, e a camisa a fenda no pescoço, como na referência.
- As cores da camisa e do colete são travadas por uma máscara de peças (`T_Part`): manchas azuis no couro ou
  marrons na camisa viram a cor mediana da peça.
- As botas são remalhadas (voxel 7 mm) e alisadas, sem o formato dos dedos.

**Detalhe 3D (Meshy):** a partir da referência de frente, o Meshy Premium gerou o personagem vestido inteiro
(`GEN_Couro_Full` no `.blend`, ~613 mil vértices). Ele já encaixa na silhueta do corpo com os braços a 30°, e
dele vêm:
- **Forma:** a superfície de fora de cada peça foi projetada até a superfície do Meshy (de −8 mm a +3 cm, com
  a camisa sob o colete parada), mantendo os pesos dos ossos do corpo.
- **Cor e relevo:** a cor e o normal map (`T_Couro_*_Normal`, parâmetro `NormalMap` dos `M_Couro_*`) foram
  transferidos do Meshy para as peças. Daí vêm as costuras, a borda do colete, os cordões, as dobras e as
  joelheiras em relevo. Pontos que não alcançaram o modelo são preenchidos com a cor vizinha da mesma peça.
- **Botas:** a forma é a da bota do Meshy, mas a malha do Meshy reduzida tinha rachaduras (154 pedaços soltos
  e 2.838 ilhas de UV), e a pele do pé aparecia por elas. Ela foi refeita fechada: casca de 4 mm para dentro,
  remalhada em voxel de 2,2 mm e reduzida (`CL4_Pes_Botas`, 22 mil vértices), com UV novo e cor e relevo
  transferidos da bota antiga por bake, com as bordas das ilhas preenchidas. A bota esquerda do Meshy
  é virada uns 15° para fora do pé, então o morph `Fit_Feet_Couro` recolhe o pé (abaixo de 30 cm) para 5% da
  largura em volta do eixo da própria bota, medido nela, e não em volta dos ossos do pé. Os pesos dos ossos
  da bota vêm do corpo.
- **Contorno do colete:** sai das cores do próprio Meshy (onde o modelo é couro marrom). A barra segue a
  referência de costas, não o Meshy (que só viu a frente e inventou as costas): 0,97 m no meio e cerca de
  1,0 m nas laterais, na frente e atrás, com uma leve ponta no meio. A superfície do colete é alisada depois da
  projeção, para não copiar as facetas do Meshy.
- **Costas pela referência:** nas faces voltadas para trás, a cor do colete e da camisa vem da imagem
  `REF_Outfit_Couro_Back.png`, projetada de trás (só onde a imagem tem a cor da peça certa). Daí vêm a costura do
  meio, a borda da barra e o marrom igual ao da frente; o relevo do Meshy nas costas do colete é suavizado.
- **Camisa por baixo:** todo ponto da camisa que ficaria fora do colete, onde o colete a cobre, é empurrado 7 mm
  para dentro dele; perto da borda do colete ela pode subir no máximo poucos milímetros. Assim a camisa não
  atravessa o colete. A faixa da camisa abaixo do colete fica pelo menos 5 mm por fora da calça.
- **Limpeza da textura:** pontos da camisa que não são azul-petróleo, e pontos do colete azulados, escuros
  demais ou cor de pele, são trocados por um preenchimento suave com a cor vizinha da mesma peça. Nesses
  pontos, e onde o relevo é inclinado demais, o normal map fica plano, para não sobrar sombra do Meshy.

**Braçadeiras (refeitas):** não vêm mais do Meshy, que deixava bordas serrilhadas e manchas cor de pele. Cada
uma é um tubo de couro em volta do antebraço, de 36% a 93% do caminho do cotovelo ao punho, cortado reto nas duas
pontas, com borda enrolada, 3,5 mm de espessura, costura de pesponto perto das bordas, uma emenda escura na
lateral de fora e quatro amarrações cruzadas em 3D sobre ela. A textura é pintada pelo script
(`blender/scripts/couro/bracadeiras.py`), e o morph `Fit_Hands_Couro` afunda a pele 3 mm sob o tubo.

O morph `Fit_Torso_Couro` também garante a pele pelo menos 4 mm por dentro da camisa e do colete (antes ela
aparecia na cava da frente).

Os scripts que montam o colete e a camisa estão em `blender/scripts/couro/` (`run_all.py`, depois `c0510b.py`,
`c0509b.py`, `c0512_faixa_camisa.py` e `bake_torso.py`; texturas finais com `fix_gen.py`).

### Versão feminina

As quatro peças femininas (`Couro_F/SKM_Couro_F_*`) saem das masculinas pelo script `blender/scripts/couro/feminino.py`,
rodado em `Personagem_F.blend` com as peças e o corpo masculinos anexados (coleção `Couro_M_Src`). Sem geração nova no Meshy.

- Cada vértice segue do esqueleto dele para o dela; a diferença entre os dois corpos é alisada (300 passadas no torso,
  200 na calça, 60 nas braçadeiras, 8 nas botas) e os pesos dos ossos também, no torso e na calça. Assim a peça mantém o
  formato dela (colete liso, barra limpa) e só pega as proporções da personagem.
- Onde o corpo dela é mais cheio (peito, quadril), a peça sobe até uma folga mínima: camisa 3 mm, colete 8 mm, calça 3 mm.
  A subida se espalha 1,5 cm no espaço, para as duas camadas da peça subirem juntas.
- A camisa fica 4 mm por baixo do colete onde ele a cobre.
- O corpo dela tem os próprios `Fit_Torso/Legs/Hands_Couro` (pele coberta 4 mm para dentro da peça) e `Fit_Feet_Couro`
  (pé encolhido no eixo da bota, como no masculino).
- Materiais e texturas são os mesmos do masculino. Os itens ligam o corpo `DA_Body_F` à peça em `BodyMeshes`.

Os materiais de personagem (corpos, pano e couro) usam `M_Character_Phong`, que aceita morph targets; com o material
padrão do FBX a pele fica cinza quando um `Fit_*` está ligado.

## Curtume e couro

- **Pele crua** (`DA_Item_Pele_Crua`): o javali solta 2 ao ser esfolado (antes soltava 1 Couro pronto).
- **Curtir**: com peles na mochila, **E** no Curtume coloca todas para curtir (até 10 de uma vez). Cada pele vira 1
  **Couro** depois de 4 min (`CureSeconds = 240`), mesmo com o jogador longe. Na tela do Curtume, o botão
  "Curtir peles (N)" faz o mesmo.
- **Recolher**: o couro pronto vai para a **saída do curtume** (a coluna da direita da tela), como as roupas
  costuradas nele, e é recolhido por lá ("Recolher tudo", clique no item ou arrastar para a mochila).
  Com a saída cheia, a pele espera curtida até haver espaço.
- **Na tela**: o aviso do E mostra o que vai acontecer e o estado, ex.: "Curtir 3 peles no Curtume (curtindo 4, próxima em 3:56)".
- **Rede e save**: o servidor conta o tempo de cada pele; os clientes recebem só as contagens. O save guarda a saída
  do curtume (`Items`) e o tempo restante de cada pele (`Timers`).
- **Código**: `AIoATannery` (`IoATannery.h/.cpp`), pai do `BP_Station_Curtume`. Ajustes no Blueprint: `RawHide`,
  `Leather`, `CureSeconds`, `Capacity`.
- **Roupa completa**: 8 couros = 4 javalis.

## Materiais

Os materiais de personagem usam `M_Character_Phong` (cópia do Phong do Interchange com *Used with Morph Targets*
ligado). Sem essa opção o corpo aparece cinza assim que um morph `Fit_*` é aplicado.

## Provador experimental do Kai

O [estado da Rev9 e o roteiro de teste](Kai_Rev9.md) descrevem a cena isolada, as correções das peças e as etapas que faltam para integrar o Kai à movimentação do jogo.

## Armadura (24/12/2026)
A roupa de couro diminui o dano dos **golpes** (animais). Queda, afogamento, fome e sede não mudam. A de pano não protege de golpes: fica para o frio.

| Peça | Proteção |
|---|---|
| Colete de Couro | 9% |
| Calça de Couro | 5% |
| Botas de Couro | 3% |
| Braçadeiras de Couro | 3% |
| **Completa** | **20%** |

- As peças somam. O golpe do javali cai de 15 para 12: com 100 de vida, a morte passa do 7º para o 9º golpe.
- Aparece na dica do item, no cartão da árvore de evolução e, somada, ao lado de "Equipamento" no inventário.
- Valor por item: `BlowProtection` em `UIoAItemData` (0 a 1). Soma e teto (80%): `GetBlowProtection` e `MaxBlowProtection` em `UIoAInventoryComponent`. Aplicada no servidor em `UIoAVitalsComponent::TakeBlow`.

## Proteção contra o frio

`UIoAItemData::ColdProtection`: parte do frio que a peça segura. As peças somam, até 80% (`MaxColdProtection`).

| Pano | | Couro | |
|---|---|---|---|
| Camisa | 25% | Colete | 15% |
| Bermuda | 15% | Calça | 10% |
| Sandálias | 10% | Botas | 6% |
| | | Braçadeiras | 4% |
| **Completa** | **50%** | **Completa** | **35%** |

O pano é a melhor roupa contra o frio, e o couro, contra golpes. Dá para misturar. O total aparece no inventário ("Golpes 20% · Frio 35%"). As regras do frio estão em [Clima.md](Clima.md).
