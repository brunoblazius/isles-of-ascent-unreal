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
| 5 | Barco montado (peças) | 4 Tijolo e metal | barris e caixotes | ~800 | 120 | o que você montar | Feito (era III, precisa de pregos: `Docs/Ferro.md`) |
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
4. Barcos novos, um por vez, na ordem da tabela. ~~Canoa~~ (17/12/2026). ~~Veleiro pequeno~~ (25/12/2026). ~~Barco montado em peças~~ (26/12/2026, no lugar do veleiro grande). Próximo: barco a motor.
5. ~~Dano no casco~~ (27/12/2026): ver "Casco" no fim deste documento.

## Veleiro grande
- Casco do Meshy a partir das imagens em `SourceArt/Items/Reference/Veleiro_Grande`; velas, timão, leme e flâmula por script
  (`veleiro_grande.py`, `veleiro_grande_texturas.py`, `veleiro_grande_exporta.py`).
- Convés alto: da água ou do píer, **E** sobe a bordo primeiro; o timão só se pega de perto (2,2 m).
- Medido no jogo: 310 contra o vento, 850 de lado (vento médio), 790 a favor.
- Conhecido: dois jogadores espremidos na escada do tombadilho podem empurrar um para cima da borda.

**Lampiões do veleiro grande:** 70 cm de altura, com vidro aceso (`M_Lampiao_Luz`, parâmetros Cor e Brilho). Feitos em
`blender/scripts/veleiro_grande_lampioes.py`, porque os que vieram no casco tinham 1 m. O vidro brilha, mas não ilumina o convés.

## Barco montado (26/12/2026)

Substitui o veleiro grande da águia: o jogador monta o barco com peças, em qualquer formato. O veleiro da águia saiu da
árvore; os arquivos e os dados continuam no projeto, então um barco desses num save antigo continua funcionando.

**Montagem** (martelo, aba Barco): a primeira Base vai na água e cria o barco; as outras encaixam ao lado (3 x 3 m, até 30).
Costados, cantos, proas e popas fecham as bordas (proa e popa para 1, 2 ou 3 bases). Mastros ficam no meio de uma base. As
peças da casa de madeira, bancadas e baús também vão a bordo. Desmontar devolve a peça; uma base com algo em cima, ou que
partiria o barco em dois, não sai.

**Navegação:** igual para todos (`DA_Boat_Montado`), só visual. A frente é para onde o timão olha; um timão por barco.

| Exemplo | Tábua | Prego | Madeira | Corda | Tecido | Barra |
|---|---|---|---|---|---|---|
| Mínimo: 2 bases, timão, vela quadrada | 16 | 14 | 12 | 8 | 8 | 1 |
| Pequeno completo (16 peças) | 58 | 44 | 22 | 15 | 14 | 6 |

As 23 tecnologias somam 36 de conhecimento; o mínimo (Base, Timão, Mastro, Vela Quadrada) custa 9.

**Código:** `AIoABuiltBoat` (o casco invisível que flutua e a grade do convés), `AIoABoatMast` (velas), regras de encaixe em
`FindSpot`. **Modelos:** `blender/scripts/barco_modular.py`, `barco_modular_previa.py`, `barco_modular_exporta.py`.
**Lampião** (`AIoABoatLantern`): acende sozinho ao anoitecer e apaga de manhã, sem combustível; cada um clareia uns 4 m em
volta. Sem sombras, por desempenho. Ajustes: `Intensity`, `LitFrom`. Funciona também em terra.

**Âncora** (`AIoABoatAnchor`): **E** perto do sarilho solta ou recolhe. Solta, o barco freia e não obedece ao timão; o estado é
salvo (`Amount` da peça). O sarilho encaixa sozinho na lateral mais próxima, virado para o mar (`BoatAnchor`); proa e popa não
servem. Se algo do barco estiver embaixo dela, ela não desce e avisa. Modelos: `blender/scripts/barco_ancora.py`.

**Corrigido (26/12/2026):** depois de recarregar o mundo, o posto do piloto voltava ao padrão e o timão deixava de responder.

## Casco (27/12/2026)

Decisões do usuário: tempestade forte como evento à parte, resistência equilibrada, conserto com o martelo em qualquer lugar,
e a zero o barco **afunda para sempre, com a carga boiando**.

| Barco | Dura em tempestade forte | Conserto completo |
|---|---|---|
| Jangada | 4 min | 3 Madeira ou Tábua |
| Jangada Aprimorada | 5 min | 5 |
| Canoa | 5 min | 6 |
| Veleiro Pequeno | 8 min | 10 |
| Barco montado | 9 min + 15 s por base | 4 + 2 por base |

- **Tempestade:** só com `AIoAWeather::IsStorming()` e em alto-mar (`IsOpenSea`: nenhuma terra em 60 m). Vale com ou sem ninguém a bordo.
- **Pedra:** até 25% à velocidade máxima, nada abaixo de 150 cm/s. Areia, píer e outros barcos não danificam. O servidor confere a batida
  de quem pilota de outra máquina (`ReceiveState`: parou de repente com pedra na proa).
- **Conserto:** clique com o martelo no barco ou ao lado dele; até 10 golpes. Barco danificado não pode ser desmontado (seria conserto de graça).
- **Naufrágio:** `AIoABoat::Sink` larga o piloto, espalha a carga (porão, baús, bancadas, curtume) como `AIoADroppedItem` e some em 10 s com as peças.
- Dano salvo em `FIoASavedPiece::HullDamage` e `BuiltBoatDamage`; saves antigos carregam com o casco inteiro.
- Números em `UIoABoatData`, categoria Hull. Os sons (batida e martelo) reaproveitam os do machado, mais graves ou mais agudos.
