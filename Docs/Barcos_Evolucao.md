# Evolução dos barcos

Referências visuais aprovadas: `SourceArt/Items/Reference/REF_Barcos_Evolucao.png` e `REF_Barcos_Evolucao_Avancados.png`.
Modelagem: no Blender (`blender/Itens/`), com a geração por IA integrada; exportar para `blender/Itens/Export`.

**Os números abaixo são uma proposta inicial** para balancear em teste. O plano (Fase 7) só fixa um barco por era; os passos intermediários (jangada aprimorada, traineira) foram acrescentados depois.

| # | Barco | Era do plano | Carga (slots) | Velocidade (cm/s) | Profundidade mín. (cm) | Por dentro | Estado |
|---|---|---|---|---|---|---|---|
| 1 | Jangada | 1 Primitiva | 0 | 450 | 35 | convés aberto | Em jogo |
| 2 | Jangada aprimorada | 1 Primitiva | 12 | 500 | 40 | convés + baú + cobertura | Em jogo (melhoria na água, ver `Jangada_Estaleiro.md`) |
| 3 | Canoa | 2 Madeira | 6 | 600 | 30 | 1–2 lugares | A fazer |
| 4 | Veleiro pequeno | 3 Pedra | 20 | 700 (depende do vento) | 60 | convés | A fazer |
| 5 | Veleiro grande | 4 Tijolo e metal | 40 | 800 (vento) | 120 | convés + porão | A fazer |
| 6 | Barco a motor | 5 Industrial | 30 | 1100 | 80 | convés | A fazer |
| 7 | Traineira a motor | 5 Industrial | 80 | 1000 | 150 | **cabine de comando e porão acessíveis** | A fazer |
| 8 | Hidrofólio | 6 Futurista | 40 | 1800 | 100 | cabine + carga fechada | A fazer |
| 9 | Submarino | 6 Futurista | 100 | 900 | mergulha | interior completo | A fazer |

## Traineira (decisões)
- O jogador entra na cabine e no porão: o modelo é oco, com aberturas na escala do personagem e colisão por partes (casco, convés, cabine, porão).
- Casinha de comando com timão (posição de piloto), guindaste, escotilha do porão, barris e caixotes (armazenamento), motor com hélice na popa.

## Dados por barco
Cada barco tem um `UIoABoatData` em `/Game/IoA/Items/Boats/` (`DA_Boat_Jangada`, `DA_Boat_Jangada_Aprimorada`), ligado pelo campo `Boat` do `DA_Placeable_*`. Ele guarda velocidade, aceleração, giro, calado, profundidade mínima, tamanho do casco, `HullScale`, as posições do piloto, do leme e do baú (`CargoSpot`) e `UpgradeTo`, a receita de melhoria. Os espaços de carga vêm de `StorageSlots` do placeable (0 = sem baú).

Para um barco novo: copiar um `DA_Boat_*`, ajustar os números, criar o placeable, o item e as receitas, e apontar o `UpgradeTo` do barco anterior para a receita de melhoria dele.

## Ordem sugerida de trabalho
1. ~~Rede da jangada (teste com 2 jogadores).~~ Feito em 15/12/2026.
2. ~~Classe base de barco com dados por barco.~~ Feito em 16/12/2026 (`UIoABoatData`).
3. ~~Baú de bordo~~ (16/12/2026); falta vento (veleiros), dano e afundamento.
4. Barcos novos, um por vez, na ordem da tabela. Próximo: canoa.
