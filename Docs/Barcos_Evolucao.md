# Evolução dos barcos

Referências visuais aprovadas: `SourceArt/Items/Reference/REF_Barcos_Evolucao.png` e `REF_Barcos_Evolucao_Avancados.png`.
Modelagem: no Blender (`blender/Itens/`), com a geração por IA integrada; exportar para `blender/Itens/Export`.

**Os números abaixo são uma proposta inicial** para balancear em teste. O plano (Fase 7) só fixa um barco por era; os passos intermediários (jangada aprimorada, traineira) foram acrescentados depois.

| # | Barco | Era do plano | Carga (slots) | Velocidade (cm/s) | Profundidade mín. (cm) | Por dentro | Estado |
|---|---|---|---|---|---|---|---|
| 1 | Jangada | 1 Primitiva | 0 | 450 | 35 | convés aberto | Em jogo |
| 2 | Jangada aprimorada | 1 Primitiva | 12 | 500 | 40 | convés + baú + cobertura | Em jogo (melhoria na água, ver `Jangada_Estaleiro.md`) |
| 3 | Canoa | 2 Madeira | 6 | 600 | 30 | 2 bancos, piloto sentado | Em jogo (17/12/2026) |
| 4 | Veleiro pequeno | 3 Pedra | 20 | 700 (depende do vento) | 60 | convés | Pronto (25/12/2026) |
| 5 | Veleiro grande | 4 Tijolo e metal | 40 | 800 (vento) | 120 | convés + porão | A fazer |
| 6 | Barco a motor | 5 Industrial | 30 | 1100 | 80 | convés | A fazer |
| 7 | Traineira a motor | 5 Industrial | 80 | 1000 | 150 | **cabine de comando e porão acessíveis** | A fazer |
| 8 | Hidrofólio | 6 Futurista | 40 | 1800 | 100 | cabine + carga fechada | A fazer |
| 9 | Submarino | 6 Futurista | 100 | 900 | mergulha | interior completo | A fazer |

**Era na árvore de evolução (decisão de 25/12/2026):** o veleiro pequeno fica na era II, junto da canoa. Os barcos maiores
(do veleiro grande em diante) ficam na era III. A coluna "Era do plano" acima é a da Bíblia do Jogo, não a aba da árvore.

## Traineira (decisões)
- O jogador entra na cabine e no porão: o modelo é oco, com aberturas na escala do personagem e colisão por partes (casco, convés, cabine, porão).
- Casinha de comando com timão (posição de piloto), guindaste, escotilha do porão, barris e caixotes (armazenamento), motor com hélice na popa.

## Dados por barco
Cada barco tem um `UIoABoatData` em `/Game/IoA/Items/Boats/` (`DA_Boat_Jangada`, `DA_Boat_Jangada_Aprimorada`), ligado pelo campo `Boat` do `DA_Placeable_*`. Ele guarda velocidade, aceleração, giro, calado, profundidade mínima, tamanho do casco, `HullScale`, as posições do piloto, do leme e do baú (`CargoSpot`) e `UpgradeTo`, a receita de melhoria. Os espaços de carga vêm de `StorageSlots` do placeable (0 = sem baú).

Para um barco novo: copiar um `DA_Boat_*`, ajustar os números, criar o placeable, o item e as receitas, e apontar o `UpgradeTo` do barco anterior para a receita de melhoria dele.

## Canoa (17/12/2026)
- Receita no **Estaleiro**: 20 Madeira, 4 Tábua, 6 Corda. Nível II da árvore, 3 de conhecimento, depois da Jangada. Não é melhoria da jangada: é um barco à parte.
- Perto da **proa**, E abre a carga (6 espaços); perto da **popa**, E embarca. O piloto vai **sentado** no banco de trás e rema.
- Campos novos em `UIoABoatData`: `SeatHeight` (altura do banco, 0 = em pé), `RudderTilt` (inclinação do remo), `PaddleStroke` (balanço do remo ao remar). A pose sentada fica em `IoAHelmAnimInstance`. Coxas apoiadas no banco, joelhos acima dele, pés no piso e a mão livre na coxa; as medidas (`SeatedHip`, `SeatedLegs`, `HandOnThigh`...) ficam no topo do `.cpp`, e a mão se ajusta sozinha a cada corpo.
- Modelo: `blender/Itens/Canoa.blend` (Meshy por texto, 12 mil faces, piso interno subido para o mar não aparecer dentro, 16 peças de colisão). O visual é um pouco diferente do da folha `REF_Barcos_Evolucao.png` (proa erguida com corda).

## Veleiro pequeno (25/12/2026)

Segue as imagens `SourceArt/Items/Reference/Veleiro_Novo/`. O casco (com baú, bancos e corda) foi gerado no Meshy a partir de
`REF_Casco_Para_Meshy.png`; mastro, velas, retranca, bandeira e leme são montados no Blender por `blender/scripts/veleiro_novo.py`
(cena `blender/Itens/Veleiro_Novo.blend`, texturas em `veleiro_novo_texturas.py`). 7,6 m de comprimento, cerca de 90 mil triângulos.
O primeiro modelo (`Veleiro_Pequeno.blend`) saiu do jogo; os scripts `veleiro_vela.py` e `veleiro_jogo.py` ficam porque o novo usa funções deles.

- **Pilotar:** em pé na popa, mão direita no leme, esquerda na corda da retranca, que segue até o moitão da borda (`SheetBlock`).
- **Vento:** a vela se ajusta sozinha. De lado ou a favor, 700 a 780 cm/s conforme a força; contra o vento, `HeadwindSpeed` = 300. Nunca para.
- **Na tela:** ao pilotar, uma seta mostra para onde o vento sopra. A bandeira do mastro aponta igual, e a vela da frente (`JibMesh`) muda de lado.
- **Receita:** 30 Tábua, 12 Corda, 10 Tecido, 10 Madeira, no Estaleiro. Era II, depois da Canoa, 4 de conhecimento.
- **Borda:** a colisão é 20 cm mais alta que a borda visível, para não cair andando.
- **Importar o casco de novo:** a colisão `UCX_` só entra com o pipeline do Interchange e `import_collision_according_to_mesh_name` ligado.

## Ordem sugerida de trabalho
1. ~~Rede da jangada (teste com 2 jogadores).~~ Feito em 15/12/2026.
2. ~~Classe base de barco com dados por barco.~~ Feito em 16/12/2026 (`UIoABoatData`).
3. ~~Baú de bordo~~ (16/12/2026); falta vento (veleiros), dano e afundamento.
4. Barcos novos, um por vez, na ordem da tabela. ~~Canoa~~ (17/12/2026). ~~Veleiro pequeno~~ (25/12/2026). Próximo: veleiro grande.
5. Dano no casco (decidido em 17/12/2026, ainda não feito): só em **tempestade com ondas gigantes, furacão** ou ao **bater em pedra**. Chuva e vento comuns não danificam.
