# Bancada de Estaleiro e Jangada

## Como se joga
1. Na **Bancada de Trabalho**, crie a **Bancada de Estaleiro** (12 Madeira, 8 Graveto, 6 Corda) e posicione-a pela tela de Fabricação (B).
2. No **Estaleiro**, crie a **Jangada** (10 Madeira, 8 Corda).
3. Clique na Jangada no inventário (ou na tela B) e mire no mar; não precisa de martelo (`bBuildFromCrafting` ligado no `DA_Placeable_Jangada`). A prévia fica vermelha em terra ("Mire na água") e em água rasa ("Água rasa demais"); clique para posicionar.
4. **E** perto da jangada: pega o remo. **W/S** remam, **A/D** viram, **E** solta o remo e você fica em pé no convés.
5. Quem não está remando pode subir e andar na jangada; ela leva junto.

## Peças
| O quê | Onde |
|---|---|
| Código da jangada | `Source/IslesOfAscent/Public/IoABoat.h`, `Private/IoABoat.cpp` |
| Encaixe "na água" | `EIoASnap::Water` em `IoAPlaceableData.h`; ramo em `UIoABuildComponent::ComputePlacement` |
| Subir/descer, rede | `UIoAInventoryComponent`: `BoatInReach`, `PilotedBoat`, `Server_Board`, `Server_LeaveBoat`, `Server_BoatState`, `PressInteract` (testes) |
| Avisos na tela | `IoAHudWidget.cpp` ("Remar na …", "Sair da …") |
| Estação | `BP_Station_Estaleiro` (StationId `Estaleiro`), `DA_Placeable_Estaleiro` (Mesh = `SM_Station_Estaleiro`) |
| Jangada | `DA_Placeable_Jangada` (PieceClass `IoABoat`, Snap Water, Height = profundidade mínima 60 cm) |
| Itens e receitas | `DA_Item_Estaleiro`, `DA_Item_Jangada`, `DA_Recipe_Estaleiro(_Posicionar)`, `DA_Recipe_Jangada(_Posicionar)`; as duas receitas de fabricar estão em `DA_TechTree` |
| Modelos | Meshy a partir das imagens de referência; fontes em `blender/Itens/Estacoes.blend` (`SM_Station_Estaleiro`) e `Barcos.blend` (`SM_Jangada`, leme); exportados em `blender/Itens/Export` |

## Como a jangada funciona
- Boia no `WaterBodyOcean` do mapa: altura e inclinação vêm das ondas, calculadas em cada máquina (amostra o centro, proa, popa e lados).
- A máquina de quem rema calcula o movimento (resposta imediata) e manda a posição ao servidor ~15 vezes por segundo; o servidor recusa saltos maiores que 1 s de velocidade máxima e repassa a todos. Os outros suavizam e projetam um pouco à frente.
- Encalha quando a proa (ou a popa, de ré) chega em água com menos de `MinDepth` (35 cm).
- Sem ninguém no remo, para devagar. Se quem rema morrer ou a jangada for desmontada, o remo fica livre.
- É salva no mundo como qualquer construção (posição atual).
- Ajustes por barco no `UIoABoatData` (`/Game/IoA/Items/Boats/`): `MaxSpeed` (450 cm/s), `Acceleration`, `TurnSpeed`, `Draft`, `MinDepth`, `HalfSize`, `PilotSpot`, `RudderSpot`, `CargoSpot`. Os valores em `IoABoat.h` só valem para barco sem dados.
- `HullScale` (1.15): aumenta casco, `HalfSize` e `PilotSpot` juntos no BeginPlay. Muda o tamanho de qualquer jangada sem refazer o modelo.
- Teste com 2 jogadores (anfitrião e cliente, listen server): passou sem problemas visíveis em 15/12/2026.

## Tábua de governo (leme)
- A jangada se guia por uma **tábua de governo** na popa (não é remo). Componente `Rudder` do `AIoABoat`, malha `SM_Leme_Jangada` (2,4 m, origem na amarração de corda).
- Fica do lado direito do piloto, com o cabo inclinado para a frente (`RudderTilt` 36°), e gira como cana de leme: virar à direita leva o cabo para a esquerda (`RudderSwing` 25°). O giro vem do `TurnRate`, então todos os jogadores veem.
- Posição em `RudderSpot` (unidades do casco sem `HullScale`); a tábua mantém o próprio tamanho quando o casco aumenta.
- Modelo: referência `SourceArt/Items/Reference/REF_Leme_Jangada.png` (GPT) → Meshy Premium no Blender (`blender/Itens/Barcos.blend`, objeto `SM_Leme_Jangada`, decimado para ~4 mil faces) → `blender/Itens/Export/SM_Leme_Jangada.fbx`.
- Exportar do Blender para o Unreal com `apply_scale_options='FBX_SCALE_NONE'`: com `FBX_SCALE_ALL` a malha entrou 100× menor.

## Malha do casco (refeita em 15/12/2026)
- A malha antiga tinha buracos: foi reduzida sem soldar os vértices antes (~33 mil arestas soltas).
- Atual: Meshy Premium a partir de `SourceArt/Items/Reference/REF_Jangada.png`, em `blender/Itens/Barcos.blend` (objeto `SM_Jangada`; o de `Estacoes.blend` é o antigo), 60 mil triângulos, fechada, **Nanite desligado**.
- Ao reduzir um modelo do Meshy: primeiro `remove_doubles`, depois Decimate, e conferir que não há arestas de borda.
- O importador do MCP não sobrescreve asset; para reimportar, use `AssetImportTask` com `replace_existing` pela ferramenta `execute_python`.

## Cuidados
- Ao copiar um item de outro, troque o **PlaceRecipe** do item: é ele que diz qual receita posiciona o item (pela tela B e pelo martelo). As cópias do Tear continuavam posicionando o Tear ("Tear: Faltam materiais").
- Mudar o modelo de uma estação copiada de outra: ponha o modelo em `Mesh` do **DA_Placeable**. Trocar só no Blueprint pela automação não ficou gravado e a estação voltou a aparecer como o Tear.
- A opção "usar Meshy" do addon do Blender é guardada **por arquivo .blend**; a chave fica nas preferências.

## Pendências
- A vela é só visual (não há vento).
- Danos/afundar, âncora; barco a vela (próxima etapa do plano).
- A cobertura da jangada aprimorada ainda não protege de nada: o jogo não tem chuva. Quando tiver, usar o telhado como abrigo.

## Pose no leme (15/12/2026)

`UIoAHelmAnimInstance` monta a pose em código, no esqueleto-guia: o idle com os pés afastados, tronco um pouco inclinado e a mão direita no cabo da tábua, acompanhando o giro. A ferramenta na mão fica escondida enquanto pilota. `PilotSpot` passou para (-145, 8, 34).

Conferido em PIE com o corpo masculino (parado, virando e ao soltar). Falta ver o corpo feminino e a janela do segundo jogador.

## Jangada aprimorada (16/12/2026)

### Como se joga
1. Desbloqueie **Jangada Aprimorada** na árvore de tecnologia (depois da Jangada, 3 de conhecimento).
2. Com o **martelo** na mão, chegue perto de uma jangada no mar: aparece "Melhorar para Jangada Aprimorada (20 Tábua, 10 Corda, 6 Tecido)". O aviso fica apagado se faltar material ou desbloqueio.
3. **E** troca o modelo no mesmo lugar. Quem está em cima continua lá (sobe 40 cm e cai no convés novo). Não dá para melhorar com alguém remando.
4. Embaixo da cobertura, perto das caixas: "Abrir baú da Jangada Aprimorada", 12 espaços, salvos com o mundo.

### Peças
| O quê | Onde |
|---|---|
| Dados do barco | `IoABoatData.h`; `DA_Boat_Jangada` (`UpgradeTo` = receita da melhoria), `DA_Boat_Jangada_Aprimorada` |
| Barco com baú | `AIoABoat` agora deriva de `AIoAChest`: `GetCapacity` (StorageSlots do placeable), `GetOpenLocation` (`CargoSpot`), `GetOpenReach` (170) |
| Troca de modelo | `AIoABuildPiece::OnRecipeApplied` (chamado no `OnRep_Recipe`, em todas as máquinas) → `AIoABoat::ApplyBoatData`; `AIoABoat::ApplyUpgrade` no servidor |
| Melhoria pelo jogador | `UIoAInventoryComponent`: `BoatUpgradeFor`, `HasIngredients`, `Server_UpgradeBoat`; aviso em `IoAHudWidget.cpp` |
| Menu do martelo | `IoABuildMenuWidget.cpp` esconde receitas de barco |
| Assets | `DA_Placeable_Jangada_Aprimorada` (StorageSlots 12), `DA_Item_Jangada_Aprimorada`, `DA_Recipe_Jangada_Aprimorada` (melhoria, na `DA_TechTree`), `DA_Recipe_Jangada_Aprimorada_Posicionar`, ícone `T_Icon_Jangada_Aprimorada` |

### Números
| | Jangada | Aprimorada |
|---|---|---|
| Velocidade | 450 cm/s | 500 cm/s |
| Profundidade mínima | 35 cm | 40 cm |
| Calado | 15 | 20 |
| Tamanho | 4,5 × 2,7 m (`HullScale` 1,15) | 5,5 × 3,3 m (`HullScale` 1,0) |
| Baú | — | 12 espaços |

Os materiais da melhoria (20 Tábua, 10 Corda, 6 Tecido) são uma proposta, para balancear.

### Modelo
- Referência: `SourceArt/Items/Reference/REF_Jangada_Aprimorada_Cobertura.png` (recorte em `_Recorte.png`): vela com âncora na proa, cobertura de tábuas sobre 4 postes na popa, caixas embaixo.
- Meshy Premium no Blender → `blender/Itens/Barcos.blend`, objeto `SM_Jangada_Aprimorada`, reduzido de 3,88 milhões para 70 mil faces, fechado. Nanite desligado.
- **Orientação:** popa em -X (cobertura, piloto e leme), mastro em +X. A primeira importação saiu ao contrário; foi girada 180° no Blender.
- **Telhado:** subiu 80 cm no Blender (postes esticados): ~2,2 m livres na borda e ~2,8 m no meio, acima do convés de 0,6 m. Antes eram ~1,6 m e o personagem atravessava o telhado.
- **Colisão:** o importador Interchange ignora malhas `UCX_`, então a colisão é posta por Python (`add_simple_collisions` + `agg_geom.box_elems`). São 9 caixas: convés, caixas de carga, 4 postes, mastro, pé do mastro e telhado. Ao reimportar o FBX, refazer as caixas.
- O primeiro modelo do Meshy, sem cobertura, ficou oculto no `.blend` (`SM_Jangada_Aprimorada_SemCobertura`).
- Ícone: render do Blender em modo `-b` (Eevee, fundo transparente, câmera ortográfica), em `SourceArt/UI/Icons/T_Icon_Jangada_Aprimorada.png`.
