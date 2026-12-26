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

## Como funciona (ferramentas)
- `UIoAItemData::HarvestSounds` e `HarvestSoundVolume`: os sons da ferramenta ao acertar o que ela coleta.
  Outra ferramenta só precisa da lista preenchida no seu Data Asset.
- O servidor toca no momento do impacto (`HarvestTarget` → `Multicast_HarvestSound`) e todos ouvem. Golpe no ar não tem som.
- Cada máquina escolhe a versão, nunca a mesma duas vezes seguidas (se houver mais de uma), com tom de 0,93 a 1,07 e volume de 0,88 a 1.
- `ATT_Golpe`: volume cheio até 3,5 m, sumindo nos 40 m seguintes.
