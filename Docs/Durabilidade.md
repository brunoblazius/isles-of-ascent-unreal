# Durabilidade e conserto

Ferramentas, armas e roupas gastam com o uso. No zero, **a peça quebra e some**. Antes disso, com 15% ou menos,
aparece o aviso "Quase quebrando, conserte logo".

## Quanto dura

| Item | Dura | O que gasta |
|---|---|---|
| Machado, picareta, martelo, lança, porrete e pá de pedra | 150 | 1 por golpe que acerta (árvore, pedra, animal) ou por peça construída ou desmontada |
| Arco | 150 | 1 por flecha atirada |
| Vara de Pesca | 60 | 1 por peixe pego |
| Roupa de couro (cada peça) | 60 | 1 por golpe recebido |
| Roupa de pano (cada peça) | 60 | 1 por minuto ao relento à noite ou na chuva; teto e fogueira evitam o gasto |

Errar o golpe não gasta. A cuia e as flechas não têm durabilidade.

## Conserto

- Aba **Consertar** da tela de fabricação, no mesmo lugar onde a peça é feita: **B** para o que é feito à mão
  (machado, picareta, martelo, porrete), e a bancada certa para o resto.
- A peça volta a ficar nova. O custo é metade dos materiais da receita para uma peça no fim, proporcional ao gasto,
  com o mínimo de 1 material.

## Onde aparece

Barra embaixo do ícone (mochila, equipamento, baú e barra rápida): verde, dourada com metade ou menos, vermelha com 15%
ou menos. Peça nova não mostra barra. A dica do item mostra "Durabilidade: 120 / 150".

Havendo duas iguais, a tecla 1-7 pega a **mais gasta**; clicando na mochila, vai a que foi clicada.

## Técnico

- `UIoAItemData`: `MaxDurability` (0 = não gasta), `WearPerBlow`, `WearPerExposedMinute`. Item que gasta tem `MaxStack` 1.
- `FIoAItemStack::Wear` guarda o gasto (0 = novo) na mochila, no baú e no chão; `UIoAInventoryComponent::EquippedWear`, no corpo.
- `WearEquipped`, `WearClothes`, `RepairCost` e `Server_Repair` ficam em `UIoAInventoryComponent`; tudo roda no servidor.
- `LowDurability` (0,15) e `RepairShare` (0,5) são ajustáveis no componente.
- Saves antigos abrem com tudo novo.
