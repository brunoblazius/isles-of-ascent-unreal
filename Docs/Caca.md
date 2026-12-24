# Caça (24/12/2026)

| Animal | Vida | Ao chegar perto | Rende | Onde |
|---|---|---|---|---|
| Javali | 100 | Encara e ataca, ou foge | 2 Carne Crua, 2 Pele Crua, 2 Osso | `Spawner_Javali` (3) |
| Galinha-do-mato | 20 | Sempre foge, com voos curtos | 1 Carne Crua, 3 Pena | `Spawner_Galinha_1` a `_3` (3 cada) |

## Galinha-do-mato
- Cisca e anda pela grama. Com um jogador a 5,5 m, foge a 3,3 m/s e a cada poucos segundos voa baixo (uns 80 cm) por cerca de 7 m. Não voa para o mar nem para um barranco.
- Morre com uma flecha bem puxada (dano 20 ou mais; puxada fraca pode não bastar) ou com um golpe de porrete, machado ou lança.
- Abatida no ar, cai no chão. **E** para **Depenar**. Volta em 5 minutos.
- **Mochila cheia:** o que não couber ao esfolar ou depenar cai no chão, com aviso (vale também para o javali e as flechas cravadas).

## Pena e flechas
- **Flecha com Penas** (Bancada, era II, 1 ponto, depois da Flecha): 3 Graveto, 1 Pedra, 2 Fibra e 2 Pena rendem **8 flechas**. A receita sem pena continua igual: 5 flechas.
- `UIoARecipeData::RecipeName` dá nome próprio a uma receita quando outra já faz o mesmo item.

## Peças
| O quê | Onde |
|---|---|
| Comportamento | `AIoAAnimal`. Voo: `FlutterLift` (0 = não voa), `FlutterSpeed`, `FlutterRest` e o `GravityScale` do movimento; `FlyAnim` toca no ar |
| Textos | `ButcherVerb` (Esfolar / Depenar) e `ButcheredWord` |
| Ajustes da ave | `Content/IoA/Animais/Galinha/BP_Galinha` (malha em escala 1,4 para aparecer na grama) |
| Modelo | Meshy Premium, reduzido de 3 milhões para 12 mil triângulos, texturas de 1024 |
| Scripts | `blender/scripts/galinha_malha.py` (reduz e passa a textura), `galinha_anim.py` (esqueleto, pesos, 7 animações e exportação), `icone_pena.py` |
| Fonte | `blender/Animais/Galinha/Galinha.blend` |
