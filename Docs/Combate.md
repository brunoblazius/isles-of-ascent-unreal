# Combate: fôlego, bloqueio e esquiva

## Teclas

| Ação | Teclado e mouse | Controle |
|---|---|---|
| Correr | Segurar **Shift** | Apertar o analógico esquerdo |
| Esquivar | **Ctrl esquerdo** | Botão direito (B / círculo) |
| Bloquear | Segurar o **botão direito** com arma ou ferramenta na mão | Gatilho esquerdo |

Bloqueiam: machado, picareta, pá, porrete e lança. O arco e a vara não bloqueiam, e com o martelo o botão direito
continua abrindo o menu de construção.

## Regras

| | Valor |
|---|---|
| Barra de Fôlego | 100; enche em 5 s, a partir de 1 s depois do último gasto |
| Corrida | 800 (o normal é 600); a barra cheia dura 12 s |
| Golpe mirando um animal | 10 |
| Esquiva | 25; rola cerca de 4 m; 0,4 s sem levar golpe |
| Golpe bloqueado | 20; tira 70% do dano, antes da armadura |

- Cortar, minerar, construir, golpear o ar e atirar com o arco não gastam.
- **Fôlego zerado:** não corre nem bloqueia até recuperar 20.
- **Bloqueio:** só protege de frente (75° para cada lado). Com menos de 20 de fôlego, a guarda abre e o golpe entra inteiro.
- Nadando ou no leme não há corrida, guarda nem esquiva.
- A barra de debaixo d'água passou a se chamar **Ar**.

Javali com a roupa de couro completa: 12 sem bloquear, 3,6 bloqueando.

## Onde mexer
- Valores: componente `Stamina` no `BP_ThirdPersonCharacter` (`UIoAStaminaComponent`).
- Teclas: `IMC_Default` com `IA_Sprint`, `IA_Dodge` e `IA_Guard`.
- Pose da guarda: `UIoAPlayerAnimInstance`, base do `ABP_Unarmed` e do `ABP_Lanca`.
- Rolamento: `A_Rolar`, feito a partir do `UAL_Roll` com o salto rebaixado para rolar rente ao chão; montagem `AM_Rolar`.
- Teste: `IoA.Stamina <0-100>`.
