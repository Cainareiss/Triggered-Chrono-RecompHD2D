# PS5 r7 — batalhas, estabilidade do 3D e apresentação

## Como usar

No menu do jogo, selecione um visual HD-2D e ajuste **Visual das batalhas**:

- **Original 2D**: preserva a composição original.
- **HD-2D** (padrão): aplica iluminação/cor ao fundo e mantém a interface legível.
- **Diorama 3D (experimental)**: reconstrói as camadas de batalha e seus sprites
  a partir da VRAM/OAM atual. **Estado da batalha** informa o caminho utilizado.

O renderizador Original precisa ser trocado para HD-2D, com reinício quando o
menu solicitar. Selecionar uma opção de batalha não muda o renderizador global.

O 3D não reutiliza os mapas e personagens da exploração. Agrupa peças OAM que
se tocam em cartões, preserva a ordem das camadas e mantém as faixas da interface
planas. É uma reconstrução experimental, não modelos 3D novos dos personagens.
Grupos grandes, modos não representáveis, efeitos de cor ou divergências com o
quadro original usam automaticamente o HD-2D plano. Não foi validado em todas
as batalhas, magias ou chefes do jogo.

Após uma divergência, o 3D só retorna depois de 45 quadros renderizados válidos
consecutivos; na entrada de um mapa são necessários 12. Um quadro incompatível
continua provocando retorno imediato ao 2D. Isso evita reativações repetidas em
cenas instáveis, sem manter mapas errados na tela. Capturas não avançam a espera.

## Instalação

O pacote completo contém a pasta **PPSA28361**, com executável, libc, ícone,
metadados e dois fundos de Zeal em BC7 3840x2160. Use essa pasta no mesmo local
de jogos que seu launcher já utiliza. Substitua a pasta antiga do aplicativo
com o jogo fechado; mantenha apenas uma cópia ativa desse mesmo título.

**Não apague `/data/ct-recomp`**: ROM, músicas, configurações e saves ficam lá.
O título continua sendo PPSA28361; versão interna UPDATE-r7 / 01.000.007.
Arquivos `.sfc` e `.smc`, descoberta MSU no próprio console e as correções do r6
foram preservados. O pacote traz `MSU/LEIA-ME.txt`; a pasta de dados MSU também
é criada pelo launcher. Não acompanha ROM, trilhas PCM nem filmes.

Em `/data/ct-recomp/MSU`, nomes como `chrono_msu-1.pcm` continuam aceitos. As
correções de caminhos dos pacotes importadas do PC não mudam a descoberta direta
dos arquivos PCM. Um manifesto de pacote deve referenciar arquivos dentro de
sua própria pasta.

## Comparação com os projetos oficiais — 30/11/2026

Fontes verificadas pela API e pelo histórico Git:

- PC: [jerbanpls/Triggered-Chrono-RecompHD2D](https://github.com/jerbanpls/Triggered-Chrono-RecompHD2D),
  `main` **8385a1f49103832241c12a9121817e60093756ae**. O endereço Dittobyte
  retorna 404; o commit mais novo da main troca as referências para jerbanpls.
- PC experimental: `release/beta2` **74a0b6d2ec18e8524808edf564c4bf7c383849e1**,
  principalmente portabilidade e empacotamento para Windows/Wine.
- PS5: [savageforengland-hue/Triggered-Chrono-RecompHD2D](https://github.com/savageforengland-hue/Triggered-Chrono-RecompHD2D),
  `main` **38a2939d1ff0008bd4af3f696ae2e6fcd5ff72f4**; não houve avanço da main
  em relação à base oficial já conhecida. A API lista ainda branches de staging.
- Base original: [ThisIsAkill/ct-recomp](https://github.com/ThisIsAkill/ct-recomp),
  `main` **a6b49257e527d1f219ce6466075b5e035dd8e5f2**, já ancestral do projeto.

| Recurso pedido | Situação encontrada | Entrega r7 |
|---|---|---|
| Filmes PS1/DS / vídeo MSU | Não há player integrado no código PC examinado | Não incluído; cenas do SNES são diferentes de filmes |
| 60 fps | O agendador já busca 60,0988 Hz; não é uma nova opção de desbloqueio | Mantido; desempenho real depende da cena e do PS5 |
| Widescreen nativo sem zoom | Ainda consta no roadmap; requer renderização ampliada, carregamento de tiles e ajustes por cena | Não incluído; Stretch apenas estica a imagem |
| 120/144 Hz com interpolação | Planejado no roadmap | Não incluído; saída de vídeo 120 Hz não implica animação interpolada |
| Pacotes de modelos/texturas/áudio | Correções concretas na main do PC | Incorporadas: validação de caminhos e correção de ponteiro após realloc |
| Menu rápido, rewind, câmera lenta e overlays | Implementados na linha PC, com alterações coordenadas de saves, input e controle de tempo | Integração pendente; não substituímos o menu PS5 nem sua persistência sem testar esse conjunto |
| Maior cobertura do recompilador | PC registra 2115 rotinas conhecidas e novos caminhos de dispatch | Integração pendente com replays de ROM; o pacote PS5 continua engine-only com fallback |

As correções de pacotes vêm dos commits PC `56f8fef`, `e065acb` e `8882909`.
O último evita perder o ponteiro realocado quando um modelo de manifesto está
incompleto. Os testes de caminhos válidos, travessia, links e modelos inválidos
vieram junto. A validação com sanitizadores também encontrou uma ordenação com
ponteiro nulo em pacotes sem imagens; corrigimos esse caso no r7.
Não há alteração nova de geometria HD-2D entre a base PS5 oficial
e os commits próprios da main PC examinada.

## Validação e limites

Compilação nativa com LLVM 19, SDK payload v0.4.2, SDK OpenGL 1.0.2 e SDL
`8c56053f13ca13a0c050de613706ff69eb615836`, com o patch de vídeo/áudio do projeto.
O SDK inclui seleção dinâmica de 1080p/1440p/2160p. O perfil inicial 1080p/60
do recibo SDL não é o limite dessa seleção.

Testes locais direcionados: `battle_scene`, `scene3d`, `hd2d_upload`,
`cutscene_scene`, `settings`, `packs`, `music`, `music_no_dirent` e
`check_agnostic`. O teste OpenGL usa uma batalha sintética, verifica entrada no
3D, preservação de pixels do HUD, saída imediata por incompatibilidade e espera
de 45 quadros para retorno. O teste de geometria inclui sprites compostos,
limites de grupos, tiles atravessando quadrantes e estados PPU não suportados.

`battle_scene`, `packs` e `music` passaram também com AddressSanitizer e
UndefinedBehaviorSanitizer, parando no primeiro erro indefinido. A detecção de
vazamentos foi desativada porque LeakSanitizer não funciona sob o rastreamento
de processos deste ambiente; esse resultado não é uma auditoria de vazamentos.

**Sem teste físico no PS5 e sem replay da ROM neste ambiente.** A compilação e
a integridade do SELF não comprovam inicialização no console. O relato anterior
de versões antigas e novas não iniciarem continua sem causa confirmada. Se
persistir, preservar os logs antes de trocar configurações ou reinstalar.

Aceitação no console: iniciar, carregar save normal e state, testar MSU, mudar
resolução e reiniciar, explorar mapas, entrar/sair de batalhas, usar magias,
abrir/fechar menus, verificar cenas e voltar à exploração. A arte de fundo foi
gerada para este pacote e não extraída da ROM.

Para reproduzir os fundos: `python3 -m pip install Pillow ispc_texcomp`, depois
`python3 packaging/ps5/make_background.py DIRETORIO_SCE_SYS`. O script nativo
faz essa conversão automaticamente e valida o formato na criação do aplicativo.
