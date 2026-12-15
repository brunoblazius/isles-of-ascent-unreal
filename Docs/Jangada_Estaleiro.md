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
- Ajustes em `IoABoat.h`: `MaxSpeed` (450 cm/s), `Acceleration`, `TurnSpeed`, `Draft`, `MinDepth`, `HalfSize`, `PilotSpot`.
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
- Danos/afundar, âncora, baú da jangada; barco a vela (próxima etapa do plano).
- Jangada aprimorada: ainda sem modelo importado (só os FBX `SM_Jangada_Aprimorada*`); ela vai herdar o `HullScale`.

## Pose no leme (15/12/2026)

`UIoAHelmAnimInstance` monta a pose em código, no esqueleto-guia: o idle com os pés afastados, tronco um pouco inclinado e a mão direita no cabo da tábua, acompanhando o giro. A ferramenta na mão fica escondida enquanto pilota. `PilotSpot` passou para (-145, 8, 34).

Conferido em PIE com o corpo masculino (parado, virando e ao soltar). Falta ver o corpo feminino e a janela do segundo jogador.
