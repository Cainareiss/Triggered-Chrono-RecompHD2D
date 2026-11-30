# r8 — protótipo de filmes no PS5

## Escolha dos vídeos

Em 30/11/2026, Cainã escolheu a conversão **960×720** dos dez filmes extraídos
por solicitação dele da sua ROM DS. Proporção 4:3, Lanczos + nitidez leve,
MPEG-1/MP2. A alternativa 256×192 permanece disponível caso 720p pese no PS5.
São arquivos do usuário, separados do pacote público e do repositório.
Não é um remaster com IA. A escolha não ativa gatilhos narrativos ainda ausentes.

## Teste direto no console

1. Instale a pasta completa PPSA28361 com o jogo fechado. Preserve
   `/data/ct-recomp`: seus saves, ROM e MSU não precisam ser substituídos.
2. Abra o menu do jogo, aba **Filmes**, e escolha **Reproduzir clipe de teste**.
3. O clipe de seis segundos mostra um padrão colorido em movimento e um tom.
   É material sintético de diagnóstico, não um filme de Chrono Trigger.
4. **X** pausa/continua. **Círculo** ou **Options** pula. No teclado, espaço
   pausa e Esc/Enter pula. Ao terminar ou pular, o jogo retoma no mesmo ponto.

O pacote traz `CUTSCENES/teste.mpg`. O aplicativo cria a pasta persistente
`/data/ct-recomp/CUTSCENES` quando chega ao laço principal. Para uma abertura
própria, coloque `abertura.mpg` nessa pasta pelo FTP e use **Reproduzir abertura**.
Não é necessário importar ou gerar cache no computador para reproduzir um
arquivo que já esteja no formato suportado.

**Abertura ao iniciar partida** é opcional e desligada por padrão. Só roda
quando o contador da partida está em zero, não ao retomar um estado posterior.
Essa é uma abertura antes de começar a execução da partida, não um gatilho
sincronizado com a introdução original nem com eventos da história.

## Formato e limites

- Contêiner MPEG program stream, vídeo **MPEG-1**, áudio **MP2**, extensão `.mpg`.
  Vídeo sem áudio também funciona.
- Até **1280x720, 60 fps**, dimensões pares. Isso é limite aceito pelo protótipo,
  não uma garantia de desempenho nesse limite no console.
- **MP4/H.264, MPEG-2 e arquivos brutos STR/DS ainda não são suportados.**
  Trocar a extensão não converte o vídeo.
- Filmes e trilhas originais não são distribuídos. `teste.mpg` foi produzido
  localmente com fontes sintéticas do FFmpeg; o comando está no script
  `packaging/ps5/make_movie_test.sh`.
- O decodificador PL_MPEG ignora os timestamps PTS do contêiner. Arquivos com
  timestamps irregulares ou atrasos específicos podem perder sincronização.
  A validação deste protótipo usa fluxos regulares gerados para teste.

Busca por nome fixo, sem depender de enumeração de diretório do PS5:
`/data/ct-recomp`, pasta do executável, `/app0`, `/mnt/usb0/ct-recomp` e
`/mnt/usb1/ct-recomp`, sempre dentro de `CUTSCENES`. O primeiro arquivo existente
tem prioridade; um arquivo inválido nessa pasta gera erro, não é trocado
silenciosamente por outra cópia.

## Integração

A ação do menu agenda a reprodução entre dois quadros da máquina. Durante o
vídeo não são chamados o agendador do jogo nem o mixer MSU; a RAM e a posição do
decodificador da música permanecem paradas. O player usa o dispositivo de áudio
48 kHz já aberto, converte MP2 para estéreo S16 e respeita o volume geral.
O pequeno áudio já enfileirado do jogo é descartado ao entrar, então pode haver
uma breve descontinuidade na retomada. Não implementa rewind de música.

A imagem usa uma textura RGBA do backend existente do menu, com barras pretas
e proporção preservada. Não recebe bloom, zoom nem perspectiva HD-2D. A fila de
áudio do filme é drenada no término normal e limpa ao pular; o relógio do jogo
é reiniciado ao sair. Desconectar o controle ou perder foco pausa o vídeo.
Eventos de conexão são devolvidos à camada de controles do jogo na saída.

Arquivo ausente/incompatível, falta de progresso ou falha de áudio devolvem o
controle com uma mensagem. Não existe reprodução automática de filmes de
batalhas, chefes ou final nesta etapa. O recurso continua experimental.

## Validação

- Teste ROM-free de MPEG-1 + MP2, vídeo sem áudio, dimensões/proporção, alfa
  opaco, descoberta da pasta, arquivo ausente, MP4 renomeado, MPEG-2,
  dimensão excessiva e cabeçalho truncado.
- Teste OpenGL real com leitura de pixels: imagem vermelha central, barras
  pretas e ausência de deformação; término, pular, encerrar e pausa/retomada.
- O teste mantém a RAM do jogo preenchida com sentinelas e verifica que fica
  intacta; verifica também limpeza/restauração do estado da fila de áudio.
- Regressões direcionadas de HD-2D, batalha, música, configurações e separação
  entre motor e jogo.

Os testes de decodificação e do player também passaram com AddressSanitizer e
UndefinedBehaviorSanitizer. LeakSanitizer ficou desativado por incompatibilidade
com o rastreamento de processos deste ambiente; não é uma auditoria de vazamentos.

Ainda requer teste físico no PS5 com o clipe incluído e depois com um filme
válido do usuário. Compilar e validar o SELF não comprova que a falha de boot
anterior esteja resolvida. As melhorias adiadas estão em `PS5-FUTURE.md`.
