# Sincronização dos filmes com a história

O perfil de Chrono Trigger acompanha as escritas dos eventos da ROM, uma vez por quadro emulado. Lê a localização de nove bits em `$7E0100` e o progresso da história em `$7F0000`. O comando de evento `$EA` também registra a música em `$7E29AE`, antes de chamar o processador de áudio. Esse sinal funciona com áudio original, MSU ou áudio silenciado.

A tabela contém spoilers. Os endereços e valores são hexadecimais. A coluna “posição” começa no primeiro byte após a contagem de objetos do evento descomprimido da tradução brasileira testada. O código usa os sinais de execução da quarta coluna, independentemente dessas posições.

| Filme | Local | Posição | Sinal da ROM |
| --- | --- | --- | --- |
| `m1_ds.mpg` | Descoberta de Robo, `0E2` | `0CA4` | O roteiro ativa o bit 0 de `$7F0148` no primeiro estágio do reparo, com progresso `33–37`. |
| `m2_ds.mpg` | Encontro com Ayla, `111` | `052E` | O roteiro troca a música para `0B` com progresso `6C` na entrada de Ayla. |
| `m3_ds.mpg` | Abertura da Caverna Mágica, `0A3` | `0406` | O progresso passa de `84` a `87`. |
| `m4_ds.mpg` | Confronto com Magus, `0AC` | `053C` | O diálogo anterior ao combate troca a música para `28` com progresso `89`. A outra rota do mesmo mapa usa outro progresso. |
| `m5_ds.mpg` | Voo dos dáctilos, `127` | `02D7` | O progresso passa de `90` a `93` imediatamente antes da troca para `1F3`. O leitor aceita o quadro que termina em qualquer um desses dois mapas. |
| `m6_ds.mpg` | Primeira viagem da Epoch, `0F3` | `06C8` | O progresso passa de `AB` a `AE` no hangar. |
| `m7_ds.mpg` | Palácio do Oceano, `1A3/1A4/1A5/1A7` | `11C4` | As quatro localizações compartilham o roteiro que avança o progresso de `C9` a `CB`. |

A abertura segue a opção própria no menu. Os epílogos `enosp1_ds.mpg` e `enosp2_ds.mpg` ficam na galeria. O contador da história, sozinho, é insuficiente para determinar a variante de final escolhida pelo jogo.

### Revisões e testes

O perfil reconhece a ROM USA 1.0 pelo SHA-1 de `game/ct/game.toml` e a tradução brasileira de SHA-1 `bb470d42f1a228a18b1d59556dd28c979f61818f`, calculados após remover um eventual cabeçalho de copiador. Uma tradução com outro hash mantém acesso manual aos filmes. Para habilitar um novo perfil, confira os comandos e os sinais da nova ROM.

`story_movies` testa as transições, localização errada, história alternativa, entrada com o evento já ativo e retomada em outro quadro. `story_movie_rom_commands` lê o índice de eventos de cada sala, descomprime o roteiro da ROM indicada e localiza o comando em seu contexto. Em seguida o interpretador busca o handler real na tabela da ROM e executa suas instruções até a escrita em WRAM. O teste confere o filme produzido e verifica que ele só dispara uma vez. Usando a cópia brasileira, as dez combinações de comando e sala reproduziram as sete associações da tabela.

Também exercitamos os sete eventos no motor completo com a ROM brasileira. O ponto inicial de cada ensaio foi uma cópia privada de um save da gravação `gato_battle.txt` no quadro 5500. Preparamos sala, grupo, progresso e os flags de entrada do capítulo. No ensaio do filme 2 preparamos também os atributos do grupo para vencer o combate. A partir daí, apenas entradas de controle avançaram a partida. Cada roteiro original solicitou o filme esperado.

| Filme | Posição inicial (X, Y em hexadecimal) | Quadros até a solicitação |
| --- | --- | ---: |
| 1 | `38,17` | 1.396 |
| 2 | `0F,08` | 3.530 |
| 3 | `0B,0D` | 1.366 |
| 4 | `07,14` | 1.622 |
| 5 | `07,0D` | 2.955 |
| 6 | `08,12` | 414 |
| 7 | `07,09` | 6.725 |

Os números identificam esses ensaios. O jogador pode levar mais ou menos quadros para caminhar, combater ou passar o diálogo. A medição termina quando o jogo solicita o arquivo. O teste do decodificador exercita a reprodução separadamente. Uma passagem contínua pelos capítulos, com tela, áudio e controle do PS5 físico, segue como validação de ponta a ponta.

```sh
cmake --build build --target test_story_movies
CT_STORY_TEST_ROM=/caminho/para/jogo-sem-cabecalho.sfc \
  ctest --test-dir build -R '^story_movie' --output-on-failure
```
