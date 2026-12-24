# Fome e comida (17/12/2026)

## Como se joga
- Barra **Fome** entre Vida e Sede. Do cheio ao vazio em 60 min (a sede leva 45).
- Com a fome zerada a vida não regenera e cai 0,3 por segundo. Fome e sede zeradas somam o dano.
- Para comer: **clique no item na mochila** (TAB). Só recusa quando não serviria para nada ("Você não está com fome").
- Ao renascer volta a pelo menos metade. Salva por jogador em cada mundo.

| Comida | Fome | Sede | De onde vem |
|---|---|---|---|
| Frutinhas | +6 | – | **E** nos arbustos com frutinhas vermelhas: 3 + 1 Fibra, voltam em 10 min |
| Coco | +15 | +25 | **E** embaixo do coqueiro: 3 cocos, o cacho volta em 15 min. Sobra uma **Cuia** vazia |
| Carne Assada | +40 | – | Carne de javali ou de galinha-do-mato na Fogueira (ver `Caca.md`) |
| Peixe Assado | +25 | – | Peixe do mar na Fogueira (ver `Pesca.md`) |
| Carne Crua | não dá para comer | – | Asse antes |

## Na ilha
- **75 coqueiros** em grupos na praia (ator `Coqueiros`), 11 deles perto do início. O cacho é uma malha separada: some quando colhido e a palmeira fica de pé.
- **220 arbustos com frutinhas** (ator `Arbustos_Frutinhas`), trocados no lugar de arbustos comuns. Os outros continuam dando Fibra e Graveto.
- O coqueiro ainda não pode ser cortado com o machado.

## Peças
| O quê | Onde |
|---|---|
| Fome | `UIoAVitalsComponent`: `Hunger`, `MaxHunger`, `HungerMinutes`, `HungerDamagePerSecond`, `Eat`, `RestoreHunger`; salva em `FIoAPlayerSave::Hunger` (-1 = cheia) |
| Comer | `UIoAItemData::HungerRestore`, `IsFood()`, `IsConsumable()`. Usa o mesmo caminho de beber: `RequestDrink` / `Server_Drink`; `DrinkLeaves` é o que sobra |
| Colheita | Duas regras em `DA_HarvestRules` (cacho e arbusto) |
| Modelos | `blender/Itens/Vegetacao.blend` (coqueiro e coco do Meshy, reduzidos); assets em `Content/IoA/Vegetacao` |

- `SM_Coqueiro_Cocos` tem `Negative Bounds Extension` Z 577: os limites vão até o chão para o cacho ser alcançado de baixo. Refaça se reimportar.
- Teste: `IoA.Hunger 20` põe a fome de todos em 20 (servidor).

## Ordem combinada dos próximos passos
1. ~~Fome e comida~~
2. ~~Canoa~~ (`Barcos_Evolucao.md`)
3. Algumas armas (Fase 12 da Bíblia: porrete na era 1; arco e flecha e machadinha na era 2)
4. Próximos passos da Bíblia do Jogo

Decidido: chuva **não** apaga a fogueira.
