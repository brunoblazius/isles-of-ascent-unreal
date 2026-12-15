# Evolução dos barcos

Referências visuais aprovadas: `SourceArt/Items/Reference/REF_Barcos_Evolucao.png` e `REF_Barcos_Evolucao_Avancados.png`.
Modelagem: no Blender (`blender/Itens/`), com a geração por IA integrada; exportar para `blender/Itens/Export`.

**Os números abaixo são uma proposta inicial** para balancear em teste. O plano (Fase 7) só fixa um barco por era; os passos intermediários (jangada aprimorada, traineira) foram acrescentados depois.

| # | Barco | Era do plano | Carga (slots) | Velocidade (cm/s) | Profundidade mín. (cm) | Por dentro | Estado |
|---|---|---|---|---|---|---|---|
| 1 | Jangada | 1 Primitiva | 0 | 450 | 35 | convés aberto | Em jogo |
| 2 | Jangada aprimorada | 1 Primitiva | 12 | 500 | 40 | convés + baú | Falta escolher o modelo (3 FBX em `Content/IoA/Items/Meshes`) |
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

## Ordem sugerida de trabalho
1. Rede da jangada (teste com 2 jogadores), antes de qualquer barco novo.
2. Classe base de barco reaproveitada de `IoABoat` (piloto, colisão, boia) com dados por barco.
3. Vento (veleiros), baú de bordo, dano e afundamento.
4. Barcos novos, um por vez, na ordem da tabela.
