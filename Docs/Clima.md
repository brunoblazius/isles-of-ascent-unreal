# Clima: chuva e vento

## Como funciona no jogo
- O tempo alterna sozinho entre seco (6 a 15 min) e chuva (2 a 5 min). A chuva chega e vai embora aos poucos, em ~15 s.
- Com chuva: o céu fecha (nuvens de tempestade), o sol enfraquece (sombras suaves), a névoa engrossa e toca o som de chuva.
- As gotas param no primeiro objeto acima do chão: telhados, pisos de cima, a cobertura da jangada aprimorada e copas de árvore. Quem está embaixo fica seco.
- HUD, acima da barra de vida: "Chovendo" (azul) ou "Abrigado da chuva" (dourado). Embaixo de um teto o som fica abafado e mais baixo.
- O vento muda de direção e de força a cada 25–50 s (mais forte na chuva) e inclina as gotas.
- Todos os jogadores veem a mesma chuva e o mesmo vento: o servidor decide e replica; cada máquina desenha as próprias gotas em volta da câmera.

## Testar
- Console (no servidor/anfitrião): `IoA.Rain 1` começa a chover agora, `IoA.Rain 0` para. Depois o ciclo segue sozinho.
- Para ver rápido, diminua `FadeTime` do ator no Play.

## Peças
| O quê | Onde |
|---|---|
| Código | `Source/IslesOfAscent/Public/IoAWeather.h`, `Private/IoAWeather.cpp` (`AIoAWeather`) |
| Ator no mapa | `IoAWeather` em `L_Island01_Blockout` (um por mapa, como o `IoAHarvestManager`) |
| Aviso no HUD | `IoAHudWidget.cpp` (`WeatherText`) |
| Gota | malha `/Engine/BasicShapes/Plane`, material `/Game/IoA/VFX/Chuva/M_Chuva_Gota` (translúcido, sem luz) e instância `MI_Chuva_Gota` (`Cor`, `Opacidade`) |
| Som | `/Game/IoA/Audio/S_Chuva_Loop` (loop de 20 s, sem compressão/PCM), gerado por script: ruído rosa filtrado, grave de fundo e gotas feitas de rajadas curtas de ruído (sem tons, que soavam como um chiado agudo). Fonte em `SourceArt/Audio/S_Chuva_Loop.wav` |

## Ajustes (no ator `IoAWeather`)
- Ciclo: `ClearDuration`, `RainDuration`, `FadeTime`.
- Vento: `ClearWind`, `RainWind` (cm/s).
- Gotas: `MaxDrops` (2400), `DropRadius` (15 m), `DropHeight`, `FallSpeed`, `DropSize`.
- Céu: `RainSunScale` (0,12), `RainSkyLightScale` (0,85), `RainFogScale` (4), `RainCloudCoverage`. Usa os valores do próprio mapa quando seco; as nuvens são o material do `VolumetricCloud` (parâmetros `Cloud_GlobalCoverage` e `StormClouds`).
- Som: `RainSound`, `RainVolume`; `WindSound`, `WindVolume` (ver `Docs/Sons.md`).

## Detalhes técnicos
- Gotas: um `InstancedStaticMeshComponent` com até `MaxDrops` instâncias, movidas a cada quadro (só nas máquinas com tela). Cada gota é um quad virado para a câmera e inclinado pelo vento.
- Onde a gota para: uma grade de células de 1,5 m em volta da câmera guarda a altura da superfície mais alta (traço para baixo em `WorldStatic` e `WorldDynamic`, até 48 traços por quadro, refeito a cada 6 s). Por isso um teto recém-construído leva alguns segundos para começar a segurar a chuva.
- `IsSheltered(Local)`: traço de 25 m para cima. Serve para HUD, som e, no futuro, efeitos de jogo.
- O material da gota precisa de **"Used with Instanced Static Meshes"** ligado; sem isso aparece o material cinza padrão.

## Água da chuva e sede (17/12/2026)

### Como se joga
1. **Cuia** (1 Madeira, à mão, livre desde o início): meia casca de coco, empilha até 10.
2. **Coletor de chuva** (6 Madeira, 6 Fibra, 2 Corda; desbloqueia na árvore por 1 de conhecimento): construa com o martelo, a céu aberto.
3. Enquanto chove em cima dele, junta 1 porção a cada ~20 s de chuva forte, até 10. Embaixo de teto não enche.
4. **E** no coletor: troca as cuias vazias da mochila por **Cuia com água** (uma porção cada). O aviso mostra a água guardada ("água 4/10, enchendo").
5. **Clique na Cuia com água** na mochila (TAB) para beber: +35 de sede, e a cuia vazia volta.

### Sede
- Barra **Sede** abaixo da Vida. Do cheio ao vazio em 45 min (`ThirstMinutes`).
- Com a sede zerada a vida não regenera e cai 0,5 por segundo (`ThirstDamagePerSecond`).
- Ao renascer volta a pelo menos metade. Salva por jogador em cada mundo (`FIoAPlayerSave::Thirst`).
- Teste: `IoA.Thirst 20` põe a sede de todos em 20 (servidor).

### Peças
| O quê | Onde |
|---|---|
| Coletor | `IoARainCollector.h/.cpp` (`AIoARainCollector`, deriva de `AIoABuildPiece`): `MaxWater` 10, `SecondsPerPortion` 20, `CatchHeight` 150. Água replicada e salva em `FIoASavedPiece::Amount` |
| Sede | `UIoAVitalsComponent`: `Thirst`, `MaxThirst`, `ThirstMinutes`, `ThirstDamagePerSecond`, `Drink`, `RestoreThirst` |
| Beber e encher | `UIoAInventoryComponent`: `RequestDrink`/`Server_Drink`, `CollectorInReach`, `CountFillable`, `Server_FillFromCollector`; clique na mochila em `IoAInventoryWidget.cpp` |
| Itens | Campos novos em `UIoAItemData`: `ThirstRestore`, `DrinkLeaves` (o que sobra), `FillsInto` (no que o coletor transforma) |
| Assets | `DA_Item_Cuia`, `DA_Item_Cuia_Agua`, `DA_Item_Coletor_Chuva`, `DA_Placeable_Coletor_Chuva` (PieceClass `IoARainCollector`), `DA_Recipe_Cuia`, `DA_Recipe_Coletor_Chuva` (na `DA_TechTree`) |
| Modelos | Meshy (texto) em `blender/Itens/Estacoes.blend`: `SM_Station_ColetorChuva` (40 mil faces, colisão em caixa) e `SM_Cuia` (só para o ícone). Ícones `T_Icon_ColetorChuva`, `T_Icon_Cuia`, `T_Icon_Cuia_Agua` |

### Cuidado ao testar
- Mudar propriedade de um componente pelo Python durante o Play (`set_editor_property` no `IoAVitalsComponent`) **reinicia o componente**: sede volta a 100 e o inventário zera. Use `IoA.Thirst` em vez disso.

## Beber pela barra rápida (17/12/2026)
- A **Cuia com água** agora é item de mão (`EquipSlot` Hand, `HeldMesh` `SM_Cuia`): entra sozinha na barra rápida.
- Selecione o número dela e **clique** para beber. A mão segura uma, a mochila vai repondo; a cuia vazia volta para a mochila.
- Código: `OnUseToolPressed` chama `RequestDrink` quando o item da mão é bebida; `Server_Drink` gasta primeiro a mochila e por último a da mão.
- `SM_Cuia`: Meshy, reduzido para ~6 mil faces (`blender/Itens/Estacoes.blend`), material `M_Cuia`.

## Vela que segue o vento (17/12/2026)
- A vela da jangada aprimorada é uma peça à parte (`SM_Jangada_Aprimorada_Vela`, separada em `blender/Itens/Barcos.blend`; o modelo inteiro antigo ficou como `SM_Jangada_Aprimorada_ComVela`, escondido). O pivô dela fica no eixo do mastro.
- Em todas as máquinas ela gira em volta do mastro para o lado do vento (até `SailSwing`, 50°), estufa um pouco com vento forte e **bate/tremula** quando o vento vem de frente.
- Empurra o barco: `WindBoost` 0,15 = até +15% de velocidade máxima com vento forte por trás; vento de frente tira metade disso (-7,5%). De lado não muda.
- Dados por barco (`UIoABoatData`): `SailMesh`, `SailSpot` (107, -2, 150 na aprimorada), `SailSwing`, `WindBoost`. Barco sem `SailMesh` não sente o vento.
- Código: `AIoABoat::UpdateSail`, `WindOnBoat`, `GetWindSpeed` (o servidor aceita a velocidade com o bônus).
- Ao reimportar `SM_Jangada_Aprimorada`, as 9 caixas de colisão foram salvas e recolocadas por script; repita isso se reimportar de novo.

## Raios e trovões (17/12/2026)
- Com chuva forte (`LightningMinRain` 0,8), cai um raio a cada 12–40 s (`LightningInterval`), a 0,5–2,5 km (`LightningDistance`).
- O servidor sorteia direção, distância e semente e manda para todos (`Multicast_Lightning`): todos veem o mesmo raio.
- Cada máquina: clarão em 2–3 pulsos (luz direcional `FlashLight` vinda do lado do raio + sky light ×(1+`FlashSkyLight`) + cor dos raios nas nuvens), o **raio desenhado** no céu (`Bolt`, quads com o material da gota, com 1–2 galhos) e o **trovão** depois do clarão: atraso = distância / 343 m/s, mais baixo e grave quanto mais longe.
- Sons: `S_Trovao_01..03` (gerados por script, `SourceArt/Audio`), na lista `ThunderSounds` do ator do clima.
- `FlashLight` tem `ForwardShadingPriority` -10 para o sol continuar sendo a luz da água e da névoa (sem isso aparece o aviso de "várias luzes direcionais").
- Testes: `IoA.Lightning` faz cair um raio agora; `IoA.LightningHold 1` congela o clarão e o raio para olhar (0 solta).

## Pendências
- A chuva ainda não muda outras coisas (frio, plantas). Ideia: regar plantações. Decidido: a chuva **não** apaga a fogueira.
- Água do mar/rio não serve para beber.
- Nível de água visível no barril do coletor.
- Gotas na água e respingos no chão; chão molhado (brilho).
- Raio que cai em terra (fogo, dano); animação de beber.

## Dia e noite

`AIoADayCycle` (um por mapa, ator `IoADayCycle`) move o sol e mantém o relógio do mundo.

- Um dia dura **30 minutos**: 22 de luz (6h às 18h) e 8 de noite (`DayMinutes`, `NightMinutes`). Um mundo novo, ou um save antigo, começa às 9h do dia 1.
- O relógio usa o tempo do servidor, então todos veem a mesma hora. Ele é salvo com o mundo (`UIoASaveGame::Clock`).
- A mesma luz direcional faz o sol e a lua: troca abaixo do horizonte, quando está apagada. O brilho dela, do céu e da neblina é aplicado pelo `AIoAWeather`, que mistura a chuva.
- As estrelas são o material aditivo `VFX/Ceu/M_Ceu_Estrelas` na esfera `StarDome`. Ele não recebe neblina (um céu opaco ficaria escondido por ela) e some atrás das nuvens e na chuva.
- O sol anda em passos de 0,1° (`LightStep`): com 0,05° o custo medido foi de cerca de 0,6 ms por quadro.
- Teste (servidor): `IoA.Time 21.5` avança até essa hora.

## Frio

Fica em `UIoAVitalsComponent` (servidor), na barra **Calor** do HUD.

| Situação | Barra cheia dura |
|---|---|
| Noite, sem roupa | 3 min |
| Noite, com pano completo (50%) | 6 min |
| Noite, com couro completo (35%) | 4 min 37 s |
| Noite, molhado e sem roupa | 90 s |
| Dia de chuva, molhado e sem roupa | 3 min |

- **Teto** construído: o frio cai para 40%. Árvore protege da chuva, mas não do frio.
- **Fogueira** a até 5 m: aquece tudo em 45 s e seca em 20 s.
- **Dia sem chuva:** aquece em 2 min, mesmo molhado.
- **Molhado:** cerca de 25 s de chuva forte ou 2 s nadando; seca em 90 s.
- **Barra zerada:** a vida não se recupera e cai 0,5 por segundo.
- O calor é salvo por jogador. Teste (servidor): `IoA.Warmth 20`.

## Mar e ondas

- **Força do mar:** segue o vento. A altura das ondas vai de 0,7 (sem vento) a 2,6 vezes (`WaveScale`) a do asset `WW_IslandSea`,
  mudando aos poucos (`WaveChange`, uns 30 s até a tempestade). Só a altura muda; comprimento e direção não, senão o mar "pula".
  Cada máquina calcula a sua, a partir do mesmo vento replicado. O asset não é alterado: o oceano recebe uma cópia.
- **Barcos, itens e boia** já seguiam as ondas. **Quem nada** agora sobe e desce com elas: só o corpo visível e a câmera; a física
  continua na água parada, então fôlego e afogamento não mudam. O efeito some ao mergulhar.
- **Ondas na praia:** `M_Mar_Arrebentacao` sobre 29 malhas `Praia_Ondas_*` que acompanham a costa das duas ilhas. A onda vem, quebra,
  a espuma sobe a areia e volta. Lê `MPC_Mar.Forca` (0 calmo, 1 tempestade). Penhascos ficam sem.
- **Refazer a faixa** (se o terreno da costa mudar): medir o relevo, `blender/scripts/praia_faixa.py` e `SourceArt/Terreno/praia_material.py`.

## Tempestade forte (27/12/2026)

- Uma em cada 5 chuvas (`StormChance`), avisada na tela 60 s antes (`StormWarning`). Vento de 750 a 950, ondas de até 3,8 vezes
  (`StormWaveScale`; a chuva comum vai até 2,6), céu mais escuro e raios mais frequentes. Dura o mesmo que uma chuva: 2 a 5 min.
- Quebra o casco dos barcos em alto-mar: ver `Barcos_Evolucao.md`.
- Testes: `IoA.Storm 1` começa já, `IoA.Storm 2` começa com o aviso, `IoA.Storm 0` termina.
