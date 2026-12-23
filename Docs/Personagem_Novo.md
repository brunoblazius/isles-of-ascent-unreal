# Personagem novo (corpo masculino detalhado)

Estado (22/12/2026): **em uso no jogo**. `DA_Body_M` aponta para este corpo; como o nome do asset é o mesmo, os saves antigos continuam valendo.
O corpo antigo (`SKM_Base_M`) e as roupas dele continuam no projeto, sem uso no jogo; o esqueleto dele ainda é a base das animações.

## De onde vem cada parte
- **Forma e cor:** modelo base do Meshy em pose A (`SourceArt/Characters/Meshy_Novo/Z0`), 1,90 m com o cabelo.
- **Pesos do corpo, braços e pernas:** auto-rig do Mixamo (`SourceArt/Characters/Mixamo_Novo/Novo_Base_Para_Mixamo_OBJ.fbx`).
- **Dedos:** feitos por script. O modelo tinha uma membrana unindo os dedos; ela é cortada e cada dedo tem pesos próprios.
- **Ossos:** nomes do esqueleto do jogo (`SKM_Base_M_Skeleton`), para usar as mesmas animações e roupas.

Tudo é gerado por `blender/scripts/personagem_mixamo.py` (sem abrir o Blender: `blender -b --factory-startup -P ...`):
40 mil triângulos, UV novo, cor e relevo passados do modelo original (2048×2048).

## No Unreal (`Content/IoA/Characters/Novo/`)
- `SKM_Novo_M`, `MI_Novo_M`, `T_Novo_M_*`: modelo, material e texturas.
- `RTG_Manny_To_Novo_M` + `IK_Novo_M`: retarget próprio. O modelo fica na pose em que foi esculpido; a pose do retarget é que é ajustada.
- `ABP_Novo_M_*`: as animações de mãos (punho, livres, machado, lança) ligadas a esse retarget.
- `Modular/DA_Body_M`: os dados do corpo (modelo, animações, pegadas, retrato).

## Pegada por corpo
`UIoABodyData` ganhou `FreeHandsAnimClass`, `WoodcuttingAnimClass` (antes eram caminhos fixos no código) e `Grips`:
a posição de um item na mão só para aquele corpo. Item sem entrada usa a posição do próprio item.
O corpo novo tem entradas para o arco e a lança.

- **Duas mãos no cabo** (`bFollowLeftHand`, usado na lança): o cabo gira em volta da mão direita para passar também pela esquerda,
  a cada quadro. Se a mão esquerda se afasta mais de 25°, ela soltou e a pegada normal volta.
- **Flecha longe do peito** (`NockAwayFromChest`, 2,5 cm no corpo novo): afasta do tronco a parte de trás da flecha encaixada.
- O componente do inventário atualiza depois da animação (`TG_PostUpdateWork`), para o item seguir a mão do quadro atual.

## Ossos das mãos
Os ossos da palma e dos dedos seguem a anatomia da mão esculpida, e não a direção dos ossos do corpo antigo. Antes, os dedos
fechavam uns por cima dos outros.

## Testado (22/12/2026)
| Ação | Resultado |
|---|---|
| Lança parado e correndo | mão esquerda a 0,4 cm do centro do cabo |
| Estocada | 0,4 cm; solta por uns 0,2 s ao trocar de pegada, no começo e no fim |
| Arco puxado | punho a 0,8 cm do centro; flecha fora do peito |
| Machado, pulo, nado, canoa | sem deformação |
| Dois jogadores | arco e lança iguais nas duas janelas |

Testes por script: chamar `PressUseTool` direto do Python não passa pela rede; use `SystemLibrary.set_timer`.

## Roupa de pano (`Content/IoA/Characters/Novo/Pano/`)
Recortada do modelo vestido do Meshy (`Meshy_Novo/Z1`): `SKM_Novo_Pano_Camisa` (15 mil triângulos, com o cinto de corda),
`_Bermuda` (cerca de 13 mil, com o cós) e `_Sandalia` (9 mil). As três dividem uma textura de 2048×2048 e o material `MI_Novo_Pano`.

Scripts em `blender/scripts/roupas_novo/`, nesta ordem: `medir_modelo.py` e `segmentar.py` (separam as peças pela cor),
`exportar_corpo.py` e `pose.py` (acham a pose do corpo igual à do modelo vestido; resultado em `pose_Z1.npy`) e `roupa.py -- pano`
(malha leve, textura, pesos, cós da bermuda, ajustes de pele e FBX). Os quatro primeiros gravam numa pasta de trabalho
fixa no começo de cada arquivo; ajuste o caminho antes de rodar de novo.

- `SKM_Novo_M` tem os ajustes `Fit_Torso_Pano`, `Fit_Legs_Pano` e `Fit_Feet_Pano`, que escondem a pele sob cada peça. Eles são
  feitos pelo `roupa.py`: depois de rodar `personagem_mixamo.py`, rode `roupa.py -- pano` e depois `roupa.py -- couro`,
  nessa ordem, ou o corpo fica sem eles.
- Nos itens, as peças masculinas ficam em `EquipMesh`; as femininas, em `BodyMeshes` com a chave `DA_Body_F`.

## Roupa de couro (`Content/IoA/Characters/Novo/Couro/`)
Mesmo caminho do pano, a partir do modelo vestido `Meshy_Novo/Z2`: `SKM_Novo_Couro_Colete` (17 mil triângulos, com a camisa),
`_Calca` (14 mil, com o cós), `_Botas` (10 mil) e `_Bracadeiras` (3,6 mil). Uma textura de 2048×2048 e o material `MI_Novo_Couro`.

Scripts: `segmentar_couro_medidas.py`, `segmentar_couro.py`, `pose_couro.py` (resultado em `pose_Z2.npy`), `roupa.py -- couro <pasta de
trabalho>` e `conferir_couro.py` (conta os pontos em que o corpo atravessa a roupa, parado e em pose de corrida; o certo é zero).

- `SKM_Novo_M` ganhou `Fit_Torso_Couro`, `Fit_Legs_Couro`, `Fit_Feet_Couro` e `Fit_Hands_Couro`. Longe da borda da roupa a pele
  encolhe em direção ao osso; a virilha encolhe para o quadril, que não balança com as coxas.
- Ícones das quatro peças e retrato do personagem: `icones_e_retrato.py`.
- Testado no Play em 22/12/2026: parado, correndo (frente e costas), pulo, golpe do machado, mira do arco, botas na areia,
  colete com bermuda de pano e camisa de pano com calça de couro. Depois da troca: nado, canoa e a tela de um segundo jogador.
