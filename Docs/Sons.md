# Sons

## Machado na árvore
- Quatro versões, `S_Machado_01..04` em `Content/IoA/Audio/Machado`, geradas na ElevenLabs (`eleven_text_to_sound_v3`).
  Originais em `SourceArt/Audio/Machado`; o corte e o nivelamento são do `SourceArt/Audio/machado_sons.py`.
- **Licença:** geradas no plano gratuito, só para teste. Antes de vender o jogo, gerar de novo em um plano pago.
- Pedido usado: "Single stone axe chop into a thick tree trunk, solid woody thunk with small bark splinters, close-mic,
  dry outdoor recording, realistic foley".

## Picareta na pedra e no ferro
- `S_Picareta_01` em `Content/IoA/Audio/Picareta`: a versão "B" (aguda), escolhida pelo usuário na segunda rodada.
  Original em `SourceArt/Audio/Picareta/Picareta_B1.mp3`; corte no `SourceArt/Audio/picareta_sons.py`. Vale a mesma nota de licença.
- Pedido usado: "One pickaxe strike on stone, bright metallic clink and sharp rock chip, pebbles scattering on the ground,
  mining foley, close-mic, dry".

## Golpe em animais
- Quatro versões, `S_Golpe_01..04` em `Content/IoA/Audio/Golpe`; originais em `SourceArt/Audio/Golpe`, corte no
  `SourceArt/Audio/golpe_sons.py`. Vale a mesma nota de licença.
- `HitSounds`, `HitSoundVolume` e `HitSoundPitch` no Blueprint de cada animal. Tocam em todo acerto (arma ou flecha), em
  todas as máquinas, junto com o número do dano. O golpe forte do combo soa mais alto (`HeavyHitVolume`) e mais grave (`HeavyHitPitch`).
- Pedido usado: "One heavy blunt weapon hit on a thick animal hide, deep meaty body thud, short, close-mic, dry, game combat
  foley, no voice".

## Fogueira
- `S_Fogueira_Loop` em `Content/IoA/Audio/Fogueira`: 15 s que se repetem sem emenda, a versão 1 escolhida pelo usuário.
  Original em `SourceArt/Audio/Fogueira/Fogueira_1.mp3`; nivelamento no `SourceArt/Audio/fogueira_sons.py`. Vale a mesma nota de licença.
- Componente `Crackle` do `AIoACampfire`, com o som definido no `BP_Station_Fogueira`. Cada fogueira começa num ponto diferente do som.
- `ATT_Fogo`: volume cheio até 1,2 m, sumindo nos 14 m seguintes.
- Pedido usado (em loop, 15 s): "Small wood campfire burning steadily, soft low flame rumble with gentle irregular crackles
  and pops, close-mic, dry outdoor recording, no wind, no birds".
- Modelo: Meshy, em `blender/Itens/Fogueira_Bruta.blend` (3,6 milhões de triângulos); `blender/scripts/fogueira_malha.py` reduz
  para 24 mil, passa cor e relevo para a textura, exporta o FBX e desenha o ícone.

## Vento
- `S_Vento_Loop` em `Content/IoA/Audio/Vento`: 20 s em loop, a versão 2 escolhida pelo usuário. Original em
  `SourceArt/Audio/Vento/Vento_2.mp3`; nivelamento no `SourceArt/Audio/vento_sons.py`. Vale a mesma nota de licença.
- `WindSound` e `WindVolume` (0,6) no ator `IoAWeather`: o volume e o tom sobem com a força do vento. Debaixo de um teto cai
  pela metade e fica abafado, como a chuva.
- Pedido usado (em loop, 20 s): "Gentle steady island breeze through tall grass and tree leaves, soft low airy wind with a
  light rustle, natural outdoor ambience, no whistling, no birds, no waves".

## Volumes (Configurações → Som)
- **Geral**, **Vento** e **Chuva e trovões**, de 0 a 100%. Padrão: 100%, 60% e 100%. Valem na hora e ficam salvos por máquina
  em `GameUserSettings.ini`, seção `[IoA.Audio]`.
- Código: `UIoAAudioSettings`. O Geral muda o volume do jogo inteiro; os outros dois são lidos pelo `AIoAWeather`.

## Mar

- Três sons contínuos em `/Game/IoA/Audio/Mar`, cortados por `SourceArt/Audio/mar_sons.py` (ElevenLabs, plano grátis: só teste):
  `S_Praia_Loop` (onda na areia), `S_AltoMar_Loop` (água batendo) e `S_VentoMar_Loop` (vento sem folhas).
- O `AIoAWeather` mede a distância do jogador até a costa (`GetShoreDistance`, positiva no mar) com traçados em anéis de 4 a 110 m.
- Praia: cheia até 8 m da água, some a 80 m, para os dois lados. Alto-mar: entra de 3 a 60 m mar adentro. O vento do mar
  substitui o vento com folhas entre 15 e 80 m. Tudo fica mais alto com o mar agitado e abafado debaixo de teto.
- Volume do jogador: controle **Mar** em Configurações; o **Vento** vale para os dois ventos.

## Coleta à mão

- `GatherSounds` em cada item: toca quando ele é colhido com E ou pego do chão, para todos os jogadores. Vazio = mudo.
- Frutinhas: `S_Coleta_Folhas_01` (sacudida de folhas). Fibra: `S_Coleta_Fibra_01/02` (arrancar). Cortados por
  `SourceArt/Audio/coleta_sons.py`. Os outros itens ainda não têm som.

## Passos

- `UIoAFootstepComponent`, criado pelo inventário em cada personagem e em cada máquina: observa os ossos dos pés e toca quando
  um deles encosta no chão. Fora da tela, conta por distância. `IoA.StepLog 1` escreve cada passo no log.
- Sons e volumes em `/Game/IoA/Audio/Passos/DA_Passos`, por tipo de chão. Só a **grama** tem som (camada `LI_Grass` do terreno,
  material físico `PM_Grama`).
- Sons do pacote grátis [Character Footsteps (Dirt & Grass)](https://nebula-audio.itch.io/character-footsteps-rock-grass-pack-1),
  de **nebula audio** (citar nos créditos). O autor libera o uso em jogos comerciais nos comentários: "Yes! it's royalty free".
- Andando: `S_Passo_Andar_01..06`. Correndo: `S_Passo_Correr_01..07`, mais fortes com Shift. O pé e a grama vêm juntos em cada som.
- `SourceArt/Audio/passos_grama.py` corta os originais (`Passos/Nebula/`, fora do Git): uma batida só por passo, até 0,22 s na corrida,
  porque a pisada seguinte vem em 0,30 s, ou 0,255 s com Shift. Som mais longo ou com batida dupla **soa como eco**.
- Descartados: passos gerados na ElevenLabs um a um e em duas camadas (`passos_camadas.py`), artificiais e com eco (27/12/2026).
  A segunda camada (`Brush`) continua no código, vazia. Pendente: som conforme o calçado e couro rangendo.

### Areia, madeira e pedra
- `S_Passo_Areia_01..08`, `S_Passo_Madeira_01..05` e `S_Passo_Pedra_01..08`, os mesmos andando e correndo (o volume muda).
  Cortados por `SourceArt/Audio/passos_superficies.py` de três caminhadas da ElevenLabs (**plano grátis: trocar ou gerar de novo antes de vender**).
- **Areia** (`PM_Areia`): camada `LI_Sand` do terreno. **Madeira**: tudo que o jogador constrói e os barcos, de qualquer material.
  **Pedra** (`PM_Pedra`): camada `LI_Rock`, rochas espalhadas e o que não tem material físico. A trilha (`LI_Trail`) soa como grama.

## Como funciona (ferramentas)
- `UIoAItemData::HarvestSounds` e `HarvestSoundVolume`: os sons da ferramenta ao acertar o que ela coleta.
  Outra ferramenta só precisa da lista preenchida no seu Data Asset.
- O servidor toca no momento do impacto (`HarvestTarget` → `Multicast_HarvestSound`) e todos ouvem. Golpe no ar não tem som.
- Cada máquina escolhe a versão, nunca a mesma duas vezes seguidas (se houver mais de uma), com tom de 0,93 a 1,07 e volume de 0,88 a 1.
- `ATT_Golpe`: volume cheio até 3,5 m, sumindo nos 40 m seguintes.
