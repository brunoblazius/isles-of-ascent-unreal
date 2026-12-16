# Lança: pegada, corrida e golpes

Estado em 10/12/2026. **Funciona, mas ainda precisa de refino**: o visual da pegada e da corrida foi aprovado só como
provisório ("vamos ajustar isso melhor mais para frente").

## Como o personagem é montado

- `CharacterMesh0` é o **esqueleto-guia invisível** (SK_Mannequin). É ele que toca as animações: locomoção e montagens de golpe.
- `StylizedMesh` é o **corpo visível** (SKM_Base_M). Ele copia a pose do esqueleto-guia por retarget (as ABPs de mão do `DA_Body_M`).
- Os dois esqueletos têm proporções diferentes. Por isso **a mão visível não fica exatamente onde fica a mão do
  esqueleto-guia**: a posição difere alguns cm, e a rotação tem um desvio fixo de cerca de 65° de roll.
  Qualquer arma que precise "encaixar" nos dedos tem de ser presa na mão **visível**.

## O que está ligado hoje

| Peça | O que faz |
|---|---|
| `DA_Item_Lanca_Pedra.bCarryOnBodyHand = true` | A lança fica presa no `hand_r` do **corpo visível** (código em `UIoAInventoryComponent::ApplyGrip`). |
| `CarryHoldOffset` | Encaixe para parado, andando e correndo. Calculado pelos dedos (ver abaixo). |
| `bUseHoldWhenUsing = true` + `UseHoldOffset` | Encaixe durante os golpes (montagens do pacote de lança). É o `HoldOffset` original do pacote convertido para a mão visível. |
| `HoldOffset` | Valor original do pacote de lança, na mão do esqueleto-guia. Sem uso enquanto `bCarryOnBodyHand` estiver ligado. |
| `HeldLocomotionAnim = ABP_Lanca_C` | Cópia do `ABP_Unarmed` que usa as animações `A_LancaPose_*` (parado, pulo, queda, pouso) e o `BS_Lanca_Locomocao`. |
| `BS_Lanca_Locomocao` | Mesmo layout do `BS_Idle_Walk_Run`, com as 16 `A_LancaCorrida_{Walk,Jog}_{direção}`. |
| `DA_Body_M.HandsAnimClass = ABP_M_LancaGrip_C` | Dedos fechados no cabo (pose `A_M_LancaGrip`). |

Animações em `/Game/IoA/Animations/Lanca/Corrida/`: são cópias da locomoção padrão (`MF_Unarmed_*`, `MM_Idle`,
`MM_Jump`, `MM_Fall_Loop`, `MM_Land`). Pernas e corpo vêm do original; **só os braços (upperarm, lowerarm, hand) são
recalculados** por IK para segurar a lança.

### Pegada atual ("baixa de prontidão")

Em espaço do componente do esqueleto-guia (+X = esquerda do personagem, +Y = frente, Z = para cima):
- mão direita (de trás) em `(-24, 4, 100)`, ao lado do quadril direito;
- mão esquerda (da frente) em `(2, 36, 118)`, na frente da barriga;
- a lança sai do quadril para a frente e para cima, cerca de 20° de inclinação, e a mão de trás fica a 12 cm do fim do cabo.

A pegada baixa e horizontal da primeira imagem de referência foi descartada: o cabo passava na altura da virilha.

## Armadilhas que já custaram tempo

1. **Pulso fixo nas ABPs de mão.** O `LayeredBoneBlend` das ABPs de mão filtrava a partir de `hand_l`/`hand_r`, então o
   pulso inteiro vinha da pose fixa e ignorava a animação. No `ABP_M_LancaGrip` o filtro agora começa nos dedos
   (`thumb_01`, `*_metacarpal`). **O `ABP_M_WoodcuttingIdle` (machado) e o `ABP_M_FreeHands` ainda têm o problema.**
2. **Cópias de animação desatualizadas.** As cópias antigas tinham clavículas diferentes das do original, e a lança ficava
   empinada na corrida. O `bake` agora copia todas as trilhas do original e só depois aplica os braços.
3. **Giro do quadril nas corridas de lado.** Se os braços seguem todo o giro do `spine_02`, a lança gira junto.
   `TORSO_FOLLOW = 0.3` (30% do giro). Três animações não alcançam com 0.3 e foram gravadas com mais:
   `Jog_Fwd_Left` 0.7, `Jog_Fwd_Right` 1.0, `Jog_Right` 1.0.
4. **A janela "Log de Mensagens" e os diálogos de erro de compilação** travam o MCP. Feche-os pela janela do Windows.

## Como refazer ou ajustar

Script: `Plugins/IoATools/Content/Python/ioa_tools/spear_grip.py`.

1. Antes do Play: `IoA.AutoPlay 1` e `IoA.TestSaves 1` (não toca no save real). Dê Play e equipe a lança.
2. No Python do editor:
   ```python
   import builtins; ns = {}
   exec(open(r'C:/.../ioa_tools/spear_grip.py').read(), ns)
   K = builtins.grip_ik; V = unreal.Vector
   tR, tL = V(-24, 4, 100), V(2, 36, 118)              # mude aqui para ajustar a pegada
   v = tL - tR; K['P'].update(Gr=tR, spacing=v.length(), D=v * (1 / v.length()))
   K['calibrate'](); K['bake'](K['MM'], 'A_LancaPose_Idle')   # calibra, grava o parado
   K['calibrate'](); K['bake'](K['MM'], 'A_LancaPose_Idle')   # de novo (a calibração depende da pose)
   print(K['bake_all']())                                    # erro máx. (cm) por animação; > 1 = mão não alcança
   ```
   Para animações com erro alto, grave de novo com `ns['TORSO_FOLLOW'] = 0.7` ou `1.0`.
3. Com o personagem parado: `rel = K['carry_offset'](12.0)` e salve em `DA_Item_Lanca_Pedra.CarryHoldOffset`.
4. Volte `IoA.AutoPlay 0` e `IoA.TestSaves 0`.

`calibrate()` mede onde os dedos visíveis fecham em relação à mão do esqueleto-guia. É isso que faz a IK do
esqueleto-guia colocar a mão **visível** no cabo.

## Pendências

- **Visual:** refinar a pegada e a corrida (ângulo e altura da lança, naturalidade dos braços). Parado e na corrida para a
  frente foi aprovado como provisório.
- **Mão da frente na corrida:** sai de 3 a 8 cm do cabo. Correção possível: calibrar por animação.
- **Golpes:** só o primeiro golpe do combo (`AM_Lanca_Combo1`) foi visto. Conferir os outros e a mão esquerda durante o golpe;
  as animações do pacote não foram feitas para o corpo estilizado.
- **Corpo feminino:** ainda não tem uma ABP de pegada da lança (só o `DA_Body_M` aponta para `ABP_M_LancaGrip`).
- **Machado/martelo:** mesmo bug do pulso fixo nas ABPs de mão (item 1 das armadilhas).
- Nada disso está commitado ainda.
