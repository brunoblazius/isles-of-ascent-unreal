# Armas

Estado em 17/12/2026. Pela Bíblia (Fase 12): era 1 tem porrete e lança de madeira, era 2 tem arco e flecha e machadinha.
A **lança de pedra** já existia (ver `Lanca_Pegada.md`). Esta etapa começou pelo **arco e flecha**.

## Arco e flecha: como funciona no jogo

- Coloque o **Arco** na barra (hotbar) e selecione. Ele vai na **mão esquerda**.
- **Segure o clique** para puxar a corda: a câmera chega perto do ombro direito, o personagem vira para onde a câmera olha,
  anda mais devagar e aparece a mira (+) com o número de flechas embaixo.
  A mira fica dourada quando a corda está toda puxada (0,9 s).
- **Solte o clique** para atirar. Soltar cedo demais (menos de 30% da puxada) só abaixa o arco, sem gastar flecha.
- Quanto mais puxada, mais rápida e mais forte a flecha: dano de 40% a 100% de 40, velocidade de 55% a 100% de 5000 cm/s.
- A flecha cai com a gravidade. O tiro já mira um pouco acima para cair na mira à distância do alvo.
- A flecha **atravessa jogadores**, **acerta o primeiro animal** que tocar (e fica cravada nele) ou **crava** no chão, árvore ou parede.
- **Recuperar flechas:** **E** perto de uma flecha no chão a pega de volta. As flechas cravadas num animal voltam quando
  você **esfola** a carcaça. Ao acertar um animal, a flecha tem 30% de chance de quebrar.
- Flechas cravadas somem depois de 3 minutos. Não são salvas.

| Item | Receita (Bancada) | Nível | Conhecimento | Precisa antes |
|---|---|---|---|---|
| Arco | 3 Madeira, 2 Corda, 4 Fibra | II | 3 | Lança de Pedra |
| Flecha ×5 | 3 Graveto, 1 Pedra, 2 Fibra | II | 1 | Arco |

## Testado (PIE, 17/12/2026)

- Puxar e soltar com o arco: a flecha sai, gasta 1, crava no chão.
- 4 tiros num javali em terreno plano a ~9 m: 3 cravaram nele, ele investiu, fugiu e **morreu**.
- Esfolar devolveu as 3 flechas cravadas; **E** pegou as 2 do chão (10 de volta).
- Mira sobre o ombro, mira (+) e contador de flechas na tela.

Ainda **não** testado: segundo jogador (o código replica: estado de puxar, voo e flecha cravada), quebra de flecha.

## Animações (Mixamo Pro Longbow Pack)

- O pacote está em `SourceArt/Animations/Longbow/` (zips originais e `Pro/` extraído).
- Importadas no esqueleto Mixamo do projeto (`Swimming_Skeleton`) em `/Game/IoA/Animations/Arco/Mixamo/MX_Arco_*` e passadas
  para o Manny com `RTG_Mixamo_To_Manny` (já existia, usado na natação): `/Game/IoA/Animations/Arco/A_Arco_*`.
- O Mixamo grava o deslocamento no osso raiz: todas as `A_Arco_*` têm **Force Root Lock** (raiz travada no 1º quadro).
- Montagens no slot **UpperBody**:
  - `AM_Arco_Puxar`: seção `Default` (puxar a flecha, 1 s) e depois `Mirar` em loop (segurar a mira);
  - `AM_Arco_Atirar`: recuo do tiro.
- `ABP_Arco` é uma cópia do `ABP_Unarmed` com uma camada nova: o slot `UpperBody` mistura só da `spine_01` para cima
  (Layered blend per bone, rotação em espaço da malha). As pernas seguem a locomoção normal, por isso dá para **andar
  mirando** sem deslizar. O item Arco usa esse ABP em `HeldLocomotionAnim`.
- `AM_Arco_Puxar`: a seção `Mirar` segura o último quadro da puxada (o `A_Arco_Mirar` do Mixamo girava o corpo ~30°
  e tirava o braço da mira).
- `ABP_Arco` tem como classe pai **`UIoABowAnimInstance`** (C++). Depois do grafo:
  - **carregando**: a locomoção normal do jogo (ereta). O **idle, andar e correr com arco do Mixamo não são usados**:
    o pacote todo é curvado e o usuário não quer (a cabeça também vem tombada ~55°). O braço esquerdo fica 65% na pose
    do `MM_Idle` (balança menos) e abre 12° para fora;
  - **puxando**: quadril e pernas da base de arqueiro (último quadro do `A_Arco_Puxar`) ou do `A_Arco_MirarAndar_*`
    nas 4 direções (passo sincronizado com a velocidade, 139 cm por ciclo); o tronco fica na montagem; a coluna
    (`spine_02` a `spine_04`) gira para a câmera: inclinação até ±60° e `AimYawOffset` -19,5°. Mede-se o erro da mira
    pela linha mão da corda → mão do arco.
  - As animações do Mixamo guardam a altura do quadril no osso `root` (95 cm): ao lê-las, a raiz é somada ao `pelvis`.
- Encaixe do arco:
  - **carregando** (`HoldOffset`): como no idle do Mixamo, o arco passa pelo punho **na horizontal, de frente para
    trás, na altura do quadril**, ponta da frente 20° para cima e 12° para fora. Medido correndo: folga mínima de
    12 cm até as pernas (antes atravessava a coxa);
  - **mirando** (`UseHoldOffset`): de pé apontando para a frente; troca ao puxar e volta 0,6 s depois do tiro.
- **Corda que dobra**: enquanto a flecha está encaixada, o arco troca para `SM_Arco_SemCorda` e a corda vira pedaços de
  `SM_Corda_Arco` esticados das pontas do arco até a mão. As pontas do arco dobram um pouco (`LimbFlex`). A metade de baixo
  contorna o peito (`StringRoundChest` e `StringTouchesAt` em cada `DA_Body_*`). Ao soltar, volta o `SM_Arco` normal.
- Uma **flecha encaixada** (`NockedArrow`) aparece quando a corda passa de 55% da puxada: o encaixe fica na corda,
  entre o indicador e o médio da mão direita, e a haste **apoiada em cima do punho** do arco, `ArrowRestHeight`
  (2,5 cm) acima da junta do indicador (o "em cima" do punho vai do mindinho para o indicador), não atravessando a mão.
- Importadas e sem uso: parado, andar e correr com o arco (curvados), sacar e guardar (`A_Arco_Parado`,
  `A_Arco_Andar_*`, `A_Arco_Correr_*`, `A_Arco_Sacar`, `A_Arco_Guardar`).

## Falta

- Testado com dois jogadores em 22/12/2026. Corrigido: ao soltar a corda cedo, o outro jogador continuava vendo a
  pose de arco puxado; agora cada máquina encerra a pose (`HeldDraw` em `ApplyDrawState`).
- Próximo passo (usuário): roupa de couro.

## Código

| Peça | O que faz |
|---|---|
| `IoAItemData` | Campos de arma de longe: `AmmoItem`, `RangedDamage`, `DrawTime`, `ShotSpeed`, `MinDrawFraction`, `DrawMontage`, `ShootMontage`, `AimLocomotionAnim`, `bHoldInLeftHand`; na munição: `ProjectileMesh`, `BreakChance`. |
| `AIoAArrow` | A flecha: voa (ProjectileMovement, replicada), acerta animal por overlap, crava, pode ser pega. |
| `UIoAInventoryComponent` | `StartDraw`/`ReleaseDraw` (clique segurado/solto), `Server_StartDraw`/`Server_ReleaseDraw` (o servidor confere o tempo de puxada e gasta a flecha), câmera de mira no `TickComponent`, `ArrowInReach`, `Server_PickUpArrow`, flechas devolvidas no `Server_Skin`. |
| `UIoAHudWidget` | Mira (+), contador de flechas, aviso "Pegar Flecha". |

Câmera de mira: `AimArmLength` 150, `AimSocketOffset` (0, 60, -25), `AimFieldOfView` 70, `AimWalkScale` 0,45 (no
componente de inventário). A câmera normal do jogo já é 160 de braço, (0, 55, 55) de socket e 120 de altura de alvo.

Para testar por script: `inv.press_use_tool()` / `inv.release_use_tool()`.
Observação: tirar foto do PIE pelo MCP (capture_image) às vezes solta o clique e encerra a puxada; não acontece jogando.

Modelos: `blender/Itens/Armas.blend` (arco e flecha feitos por script, textura de paleta `T_Armas_BaseColor`).

## Porrete (era 1)

- Item `DA_Item_Porrete` (cópia do machado de pedra): mão direita, `AttackDamage` 22, alcance 190 cm, reação de
  acerto `AM_Lanca_Hit`. Não corta árvore nem quebra pedra (as coletas exigem a ferramenta exata).
- Receita `DA_Recipe_Porrete`: **3 Madeira + 2 Fibra**, à mão (sem estação), era I, 1 ponto de conhecimento,
  depois do Machado de Pedra.
- Golpe: `AM_Chop` (o `UAL_Sword_Attack`, o mesmo do machado), um golpe só, sem combo: o projeto não tem outras
  animações de golpe com uma mão. Para um combo, falta um pacote de golpes (ex.: Mixamo Sword And Shield).
- Modelo `SM_Porrete` feito no Blender (`blender/Itens/Armas.blend`, mesma textura `T_Armas_BaseColor`): 78 cm,
  cabeça de 11 cm com nós, cabo enrolado em fibra; origem no meio do cabo, como o machado. Ícone `T_Icon_Porrete`.
- Testado: golpe a 1,5 m de um javali tira 22 (número e barra de vida aparecem).

## Machado de Pedra como arma (no lugar da machadinha)

- A Bíblia lista a machadinha nas armas da era 2, mas ela ficava "um machado que não corta". Decisão do usuário
  (19/12/2026): **não há machadinha**; o **Machado de Pedra** corta árvore e também é arma.
- `DA_Item_Machado_Pedra`: `AttackDamage` 12 → **20**, reação de acerto `AM_Lanca_Hit`, descrição nova.
  Comparação: porrete 22 (arma dedicada, era I), machado 20, lança 35.
