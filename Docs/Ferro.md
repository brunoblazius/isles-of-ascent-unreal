# Ferro: da ilha rochosa aos pregos

O ferro é a tecnologia da era III (abre com a Bancada de Ossos) e o caminho até o barco montado em peças.

| Passo | Onde | Receita | Conhecimento |
|---|---|---|---|
| Minério de Ferro | Ilha rochosa, com a Picareta de Pedra | 2 por golpe, 4 golpes por rocha; a rocha volta em 15 min | - |
| Forja de Pedra | Bancada | 30 Pedra, 10 Madeira | 3 |
| Barra de Ferro | Forja, 60 s (até 10 de uma vez) | 2 Minério + 1 Madeira | - |
| Bigorna | Forja | 5 Barra, 4 Madeira | 3 |
| Pregos | Bigorna | 1 Barra rende 10 | 2 |
| Peças de barco | Estaleiro | variam: ver "Barco montado" em `Docs/Barcos_Evolucao.md` | 36 (todas) |

Um barco pequeno completo, com a bigorna, gasta 16 barras: 32 minérios. A Bíblia pede picareta de bronze; enquanto ela não
existe, vale a de pedra (campo `required_tool` da regra em `DA_HarvestRules`).

## Como funciona
- `AIoAForge` herda de `AIoATannery`: a mesma espera do curtume, com combustível (`Fuel`, `FuelPerBatch`), 2 minérios por
  barra (`RawPerBatch`) e as palavras da tela. O fogo e a luz só aparecem enquanto algo está fundindo.
- **E** abre a tela da forja. A **Barra de Ferro** é a primeira da lista, com ingredientes, quantidade e o botão **Fundir**.
  Ela não é uma receita (`DA_Recipe`): a tela a monta a partir de `RawHide`, `Fuel` e `Leather` da estação. O curtume faz o
  mesmo com o Couro.
- As barras prontas caem na saída da forja. O tempo é salvo com o mundo. Desmontar devolve minério e madeira.
- Desmontar qualquer peça com a mochila cheia deixa no chão o que não couber (antes se perdia).

## A ilha
- No mesmo mapa, centro em (-112000, 62000), a cerca de 1 km da praia de casa e visível dela. Com o Veleiro Pequeno: de
  2 a 3 min com vento bom e até uns 5 contra o vento.
- 13 rochas de ferro: 4 na praia, 5 no primeiro patamar, 4 no alto. A trilha sobe da enseada (lado leste) até o alto.
- Terreno: `blender/scripts/ilha_ferro.py`. Montagem no mapa: `blender/scripts/ilha_ferro_unreal.py`. Refazer a montagem
  muda a posição das rochas já gravadas nos saves.
- A `WaterZone` passou de 204.800 para 307.200 (textura de 2048 para 3072, mesma nitidez): a emenda entre o mar perto e o
  longe aparecia como uma linha escura junto da ilha.

A forja é montada com as mesmas pedras da ilha (`SM_Stone_1` a `3`, material `MI_Stone_Set`):
`blender/scripts/forja_pedras.py`, em `blender/Itens/Forja.blend`. Fole e brasas têm textura própria (`M_Station_Forja`).
Modelos da bigorna, rocha e ícones: `blender/scripts/ferro_modelos.py`.
