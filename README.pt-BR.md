# Grafite

[English](README.md) | [Italiano](README.it.md) | [Español](README.es.md) | [Français](README.fr.md) | [Deutsch](README.de.md) | **Português (Brasil)**

Todos os seus jogos em um só lugar: os do Steam, os que você tem na Epic Games, no GOG e na Amazon Games, os do menu de
aplicativos e os baixados em outros lugares. É escrito em C++ com Qt 6, para distribuições baseadas no Debian.

## Instalar

O jeito mais rápido é o [pacote já pronto](https://github.com/crepuscolohh/grafite/releases/latest), para PCs de 64 bits
(amd64). Ele foi criado em uma distribuição baseada no Ubuntu 24.04 e contém também o Grafite Pro, que fica desativado
até você inserir uma chave. Baixe `grafite_0.5.0_amd64.deb` e depois, na pasta em que o salvou:

```bash
sudo apt install ./grafite_0.5.0_amd64.deb
```

Você também pode criá-lo por conta própria. Este repositório contém a parte gratuita do Grafite. Crie o pacote dela com
`packaging/build-deb.sh`, depois de instalar o que está listado em [Compilar](#compilar): ele fica na pasta `dist`.
Depois:

```bash
sudo apt install ./dist/grafite_0.5.0_amd64.deb
```

É preciso o Qt 6.4 ou mais recente, ou seja, Ubuntu 24.04, Debian 12 ou uma distribuição derivada deles. Um pacote serve para a
distribuição em que foi criado: se o `apt` o recusar em outra, crie-o de novo lá.

Para remover: `sudo apt remove grafite`. A biblioteca fica em `~/.local/share/grafite`, junto com os logins das lojas: para
removê-los, use antes “Sair” nas configurações.

## Usar

- **Adicionar um jogo:** arraste um arquivo ou uma pasta para a janela, ou clique em “Adicionar um jogo”. Servem programas
  Linux, AppImage, `.exe`, instaladores do Windows, ROMs e pastas inteiras.
- **Conectar uma loja:** clique em “Conectar uma loja” na barra lateral e siga os três passos. Você entra na sua conta pela
  página da loja, no seu navegador; depois copia o endereço ou o texto final e o Grafite o reconhece.
- **Instalar e atualizar:** abra um jogo da loja e clique em “Instalar”. A página “Downloads” (`Ctrl+J`) mostra a fila e as
  atualizações; um download pausado, ou interrompido ao fechar o Grafite, continua de onde estava.
- **Desinstalar:** pelo menu do jogo. Antes de excluir qualquer coisa, o Grafite mostra a pasta que será removida.
- **Configurações de um jogo:** abra a página dele, aba “Início”. Ali você escolhe Proton ou Wine, o prefix, as variáveis e as
  opções, com a mesma sintaxe do Steam (`VARIAVEL=1 programa %command% -argumento`).
- **Temas:** nas configurações. Cada tema pode ser copiado, editado, exportado e importado.
- **O que eu jogo?:** você diz quanto tempo tem e o Grafite sugere um jogo já pronto, explicando o motivo.
- **Vir de outro launcher:** “Adicionar um jogo”, “De outro launcher…” encontra os jogos do Lutris, do Heroic e do Bottles e os que você
  adicionou à mão no Steam. Eles mantêm o prefix, os argumentos e as horas; o outro launcher continua funcionando como antes.
- **Encontrar um jogo:** o botão dos filtros combina status, nota, gênero, loja e mais. Com `Ctrl` e clique você escolhe vários, para
  mudar todos juntos. Um jogo que você tem em várias lojas pode aparecer uma vez só.
- **A página de um jogo:** marque até onde chegou e o quanto gosta dele. Se você pedir, o Grafite busca a descrição, as notícias e o que o
  ProtonDB diz sobre como ele funciona no Linux. Nos jogos do Steam, mostra as conquistas.
- **Jogos grátis:** os que a Epic está dando nestes dias e os próximos. Se quiser, ele avisa quando mudam.
- **Jogos do Windows:** “Versões do Proton…” nas configurações baixa o GE-Proton. Na aba “Início” de um jogo você adiciona com um clique os
  componentes que faltam (é preciso o winetricks), um limite de quadros, a placa de vídeo e comandos para antes e depois.
- **Espaço em disco:** os maiores jogos e os arquivos do Windows deixados por jogos que você não tem mais.
- **Sempre à mão:** nas configurações você pode deixar o Grafite na bandeja do sistema, escolher um tema para a noite e pedir um aviso
  quando sair uma versão nova.
- **Um jogo não inicia?** Na página dele, “Por que não inicia?” verifica o jogo e lê os erros da última execução. Quando pode,
  sugere a correção e a aplica com um clique.
- **Jogos recém-baixados:** quando algo que parece um jogo chega à pasta Downloads, o Grafite se oferece para adicioná-lo. Dá
  para desativar isso nas configurações, onde também está o lembrete das pausas.
- **Teclado:** `Ctrl+K` abre os comandos rápidos (jogos, páginas, configurações), `Ctrl+F` busca, as setas e `Enter` abrem um
  jogo, `Esc` volta.
- **Pelo terminal:** `grafite run <id>` inicia um jogo da biblioteca.

## Grafite Pro

Quatorze recursos a mais, ativados com uma chave. Todo o resto é grátis e continuará sendo.

O código do Pro não é publicado aqui: ele está só no [pacote já
pronto](https://github.com/crepuscolohh/grafite/releases/latest). Uma cópia compilada a partir deste repositório tem
todo o resto e usa a mesma biblioteca: ao passar de uma para a outra, nada se perde.

- **Cópias dos saves:** quando você para de jogar, o Grafite copia os saves se eles mudaram. Na aba “Saves” do jogo você
  escolhe a qual cópia voltar; os atuais são copiados antes. Ficam as últimas 20 cópias automáticas, mais as que você marcar.
  Cada cópia é uma pasta comum de arquivos, que pode ser lida também sem o Grafite.
- **Modo controle** (`F11`): seus jogos em tela cheia, para escolher com o controle ou com o teclado.
- **Controle pelo celular:** leia um código QR e inicie e feche jogos pelo celular, sem instalar nada.
- **Estatísticas e o seu ano:** quando você joga, quanto e o quê, com uma imagem de resumo para salvar.
- **Metas:** por exemplo, terminar doze jogos este ano, ou não jogar mais de dez horas por semana.
- **Lista de desejos:** os jogos que você quer, com o preço no Steam e o menor já visto; se quiser, um aviso quando ele cair.
- **Álbum:** as capturas que você faz jogando, separadas por jogo. As originais ficam onde estão.
- **Diário:** quando você para, duas palavras sobre onde parou; na próxima vez o Grafite lembra você.
- **Perfis de início:** o mesmo jogo com argumentos e opções diferentes, para escolher ao lado de “Jogar”.
- **Coleções inteligentes:** elas se preenchem sozinhas conforme as regras que você escolher.
- **Concentração:** enquanto você joga, segura as notificações e mantém a tela ligada; depois deixa tudo como estava.
- **Downloads na hora certa:** só em certos horários, com suspensão ou desligamento no final, se você quiser.
- **Mudança:** a biblioteca em um único arquivo, para abrir em outro computador. Abri-lo não exige o Pro.
- **Cores do jogo:** um toque da cor da capa enquanto você está na página dele.

Para ativar: Configurações, “Conhecer o Grafite Pro”, cole a chave. A internet só é necessária nesse momento; depois funciona
também sem ela. Se trocar de computador, use “Desconectar este computador” para liberar o lugar dele. Se a chave expirar, o que
você criou continua seu: as cópias podem ser restauradas, o diário pode ser lido, as coleções ficam.

O Grafite encontra os saves pelo nome do jogo e pelos arquivos que mudam enquanto você joga. Para emuladores, e para jogos que
salvam em lugares incomuns, adicione a pasta manualmente na mesma aba.

## Idiomas

O Grafite começa em inglês. O idioma é escolhido na primeira tela e pode ser mudado a qualquer momento nas configurações:
inglês, italiano, espanhol, francês, alemão e português (Brasil). As traduções que não são inglês nem italiano ainda não foram
revisadas por quem fala esses idiomas: correções são bem-vindas.

Para adicionar um, copie `i18n/it.json`, dê ao arquivo o código do idioma e traduza os valores.
`tools/check_translations.py` mostra o que falta. Para testar sem compilar, coloque o arquivo em
`~/.local/share/grafite/i18n/` e abra o Grafite de novo.

## O que é preciso para jogar

| Jogos | É preciso |
|---|---|
| Steam | O Steam instalado: o Grafite o inicia escondido, só quando necessário |
| Windows | Proton (o do Steam também serve) ou Wine |
| Epic Games e GOG | Python 3.10 ou mais recente, mais Proton ou Wine para os jogos do Windows |
| Amazon Games | Proton ou Wine |
| ROMs | O emulador do console |
| Opcionais | GameMode, MangoHud, Gamescope, winetricks |

## O que ele não faz

- Não substitui o programa do Steam: os jogos dele precisam do Steam para iniciar. Compras, amigos e Workshop ficam lá.
- Não compra jogos nem mostra as vitrines da Epic, do GOG e da Amazon: para isso existem os sites delas.
- Não instala por conta própria os componentes extras do Windows (por exemplo, Visual C++) que alguns jogos da Epic e do GOG
  pedem: se um jogo não iniciar por causa disso, você os adiciona na aba “Início” dele.
- Não instala os jogos que a Epic entrega a outro programa, como o aplicativo da EA ou o Ubisoft Connect: ele avisa antes.
- Não sincroniza os saves com a nuvem das lojas. Com o Pro você pode colocar as cópias em uma pasta que se sincroniza sozinha.

## Dados e rede

Tudo fica em `~/.local/share/grafite`; os jogos das lojas vão para a pasta que você escolher. Os arquivos do Steam e dos
outros launchers são apenas lidos. O Grafite só usa a rede nestes casos:

- **Capas:** ele as procura no catálogo público do Steam, se você pedir ou se ativar a opção. Envia os títulos dos jogos.
- **Lojas:** só as que você conectar. Ao abrir, e quando você pede, ele lê a lista de jogos e as versões.
- **Programas das lojas:** [legendary](https://github.com/legendary-gl/legendary) para a Epic,
  [gogdl](https://github.com/Heroic-Games-Launcher/heroic-gogdl) para o GOG e
  [nile](https://github.com/imLinguin/nile) para a Amazon. São livres, não oficiais, e baixados do GitHub só depois que você
  concorda; o Grafite confere se cada arquivo é exatamente o esperado.
- **Informações dos jogos:** se você pedir ou se ativar a opção. O nome do jogo vai para o catálogo público do Steam, e o número dele no
  Steam para o ProtonDB.
- **Jogos grátis:** quando você abre a página, ou algumas vezes por dia se ativar o aviso, ele pede a lista à Epic. Envia só o seu país.
- **Versões do Proton e do Grafite:** ele pergunta ao GitHub quando você clica no botão; as do Grafite também uma vez por dia, se você ativar
  o aviso. O GE-Proton só é baixado se você o escolher, e o Grafite confere se o arquivo é o publicado.
- **Componentes do Windows:** o winetricks baixa cada um de quem o produz, só quando você adiciona um.
- **Lista de desejos (Pro):** as palavras que você busca e os números dos jogos da lista vão para o catálogo do Steam, com o seu país.
- **Grafite Pro:** só se você o ativar. O servidor de licenças recebe a chave e um código anônimo deste computador, nunca os
  seus jogos. Ao abrir, no máximo uma vez a cada duas semanas, ele pergunta se a licença ainda vale.
- **Controle pelo celular:** desligado até você ligar. Só responde aos celulares que você parear, na rede da sua casa, na porta
  47815. Se você usa um firewall, precisa abri-la: o Grafite mostra o comando. A conexão não é criptografada, então não a use em
  redes Wi-Fi públicas.

As senhas nunca passam pelo Grafite. Os logins ficam em `stores/`, que só o seu usuário pode ler: quem copiar essa pasta pode
usar as suas contas, então não a compartilhe.

## Como é feito

| Pasta | Contém |
|---|---|
| `src/core` | Biblioteca, início dos jogos, lojas: tudo o que não precisa de uma janela |
| `src/ui` | A ligação entre o programa e a interface |
| `qml` | A interface |
| `themes`, `i18n` | Temas e idiomas, em JSON |
| `tests` | Os testes, inclusive os que abrem a interface real em cada idioma |
| `packaging` | O pacote `.deb` |

O Grafite Pro e o servidor de licenças ficam em outro lugar. Aqui não há chaves privadas nem senhas: não adicione nenhuma.
Os comentários do código estão em italiano.

## Compilar

```bash
sudo apt install build-essential cmake ninja-build dpkg-dev qt6-base-dev qt6-declarative-dev qt6-svg-dev liblzma-dev libqt6sql6-sqlite qml6-module-qtquick qml6-module-qtquick-controls qml6-module-qtquick-templates qml6-module-qtquick-window qml6-module-qtqml-workerscript
cmake -S . -B build -G Ninja && cmake --build build
ctest --test-dir build -j8
packaging/build-deb.sh
```

No Debian 12, `qt6-svg-dev` se chama `libqt6svg6-dev`.

As decisões de projeto estão em [docs/design.md](docs/design.md), em inglês.

## Licença

O Grafite é grátis, mas não é software livre: você pode ler o código e compilá-lo para você, mas não redistribuí-lo sem
permissão. Os detalhes estão em [LICENSE](LICENSE), em inglês e italiano.
