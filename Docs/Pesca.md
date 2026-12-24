# Pesca

Com a **Vara de Pesca** na mão: clique mirando no mar lança a linha; quando a boia afunda ("Fisgou! Puxe agora!"),
outro clique puxa o peixe. Clicar antes da hora só recolhe a linha. Se o tempo passar, o peixe escapa e a linha
continua na água esperando outro.

## Itens e receitas

| Item | Receita | Efeito |
|---|---|---|
| Vara de Pesca | 3 Madeira + 2 Corda + 1 Osso, Bancada (1 ponto, depois da Bancada) | Pescar |
| Peixe | Mar com mais de 35 cm de fundo | Cru, não dá para comer |
| Peixe Grande | Mar com 3 m ou mais: 40% de chance | Cru, não dá para comer |
| Peixe Assado | 1 Peixe na Fogueira → 1; 1 Peixe Grande → 2 (1 ponto cada receita) | Fome +25 |

## Regras

- Alcance 11 m; a fisgada vem em 5 a 14 s e dura 1,6 s.
- A linha some se o jogador trocar de item, nadar, pilotar um barco, morrer ou se afastar mais de 15 m da boia.
- Em pé na jangada dá para pescar; no leme ou sentado na canoa, não.
- Com a mochila cheia, o peixe cai no chão.

## Onde ajustar

- `DA_Item_Vara_Pesca`, categoria **Fishing**: alcance, tempos, peixes, profundidade e chance do peixe grande.
- Código: `IoAFishingFloat` (boia, linha e fisgada, decididas no servidor) e a seção "Fishing" de `IoAInventoryComponent`.
- Teste: `IoA.FishFast 1` (fisga em 1 s) ou `2` (fisga e não solta).
- Modelos e ícones: `blender/scripts/pesca_modelos.py` → `blender/Itens/Pesca.blend`.
- Sons: `S_Pesca_Boia` (boia caindo), `S_Pesca_Fisgada` e `S_Pesca_Recolher`, cortados por `SourceArt/Audio/pesca_sons.py` da
  gravação "Rock Splash", de Fission9 (freesound.org/s/583348, licença CC0).

## Teste (24/12/2026)

Praia, píer, jangada, dois jogadores, personagem feminina, mochila cheia, peixe que escapa, recolher cedo, troca de
item, nadar com a linha na água, assar e comer. Capturas em `production/qa/evidence/pesca-*.png`.
