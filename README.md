# sistema-aquisicao-termica-ESP32
Sistema de aquisição e monitoramento de temperatura com ESP32-S3 e termopar tipo K

# Sistema de Aquisição e Monitoramento de Temperatura com ESP32-S3

Sistema de aquisição de temperatura desenvolvido com **ESP32-S3, termopar tipo K e módulo MAX6675**, destinado ao monitoramento de tratamentos térmicos realizados em amostras de materiais.

O projeto foi desenvolvido no contexto de atividades experimentais envolvendo materiais supercondutores, especialmente MgB₂, com o objetivo de facilitar o acompanhamento da temperatura nas proximidades da amostra durante os tratamentos térmicos.

## 1. Objetivos

O sistema permite realizar aquisições de temperatura de maneira automatizada, armazenando os dados para posterior análise.

A proposta surgiu da necessidade de complementar o monitoramento dos fornos utilizados no laboratório. Como o sensor interno do forno está localizado próximo à resistência de aquecimento, sua leitura pode não representar exatamente a temperatura na região da amostra.

Para isso, foi desenvolvido um sistema independente, no qual o termopar pode ser posicionado próximo à amostra, permitindo acompanhar sua evolução térmica ao longo do tratamento.

## 2. Componentes utilizados

- ESP32-S3 DevKitC-1;
- Termopar tipo K;
- Módulo MAX6675, para condicionamento e conversão do sinal do termopar;
- Botão para acionamento da aquisição;
- LED verde, indicador de aquisição em andamento;
- LED vermelho, indicador de temperatura elevada;
- Resistores para limitação de corrente dos LEDs;
- Protoboard e jumpers.

## 3. Conexões elétricas

As conexões utilizadas no projeto estão descritas na tabela abaixo.

| Componente | Pino do ESP32-S3 |
|---|---|
| MAX6675 - SCK | GPIO 12 |
| MAX6675 - CS | GPIO 14 |
| MAX6675 - SO | GPIO 13 |
| Botão | GPIO 4 |
| LED verde | GPIO 5 |
| LED vermelho | GPIO 6 |

O módulo MAX6675 é alimentado diretamente pela placa ESP32-S3, utilizando os pinos de 3,3 V e GND.

O botão é conectado entre o GPIO 4 e o GND, utilizando o resistor de pull-up interno do microcontrolador.

Cada LED deve possuir seu próprio resistor em série para limitação de corrente. Recomenda-se utilizar resistores entre 220 Ω e 330 Ω.

**Atenção:** confira a identificação dos terminais do módulo MAX6675 e a polaridade dos LEDs antes de realizar as conexões.

## 4. Funcionamento

O sistema opera como um ponto de acesso Wi-Fi independente, dispensando a necessidade de uma rede externa.

Após a inicialização, o ESP32-S3 disponibiliza uma rede Wi-Fi própria. Um computador ou celular pode se conectar a essa rede e acessar a interface de monitoramento pelo navegador.

A aquisição pode ser iniciada pelo botão físico ou pela interface web.

Durante o funcionamento:

1. O termopar realiza a medição da temperatura.
2. O módulo MAX6675 converte o sinal do termopar para uma informação digital.
3. O ESP32-S3 processa e registra os valores medidos.
4. Os dados são armazenados na memória interna utilizando o sistema de arquivos LittleFS.
5. A interface web apresenta a temperatura, o estado da aquisição e o gráfico de evolução térmica.

O LED verde permanece aceso durante a aquisição. O LED vermelho é acionado quando a temperatura atinge ou ultrapassa 900 °C.

O sistema possui duração máxima de aquisição configurada em cinco horas, evitando que uma sessão permaneça ativa indefinidamente.

## 5. Interface web

A interface disponibiliza:

- Visualização da temperatura atual;
- Indicação do estado da aquisição;
- Início e encerramento de sessões;
- Gráfico de temperatura em função do tempo;
- Estatísticas dos dados adquiridos;
- Listagem das sessões armazenadas;
- Download dos arquivos de aquisição em formato CSV.

Para acessar a interface:

1. Ligue o ESP32-S3.
2. Conecte o computador ou celular à rede Wi-Fi criada pelo dispositivo.
3. Abra um navegador.
4. Acesse o endereço `http://192.168.4.1`.

A data e o horário da sessão são sincronizados pelo navegador quando a interface é acessada.

## 6. Armazenamento dos dados

Os dados são armazenados na memória flash do ESP32-S3 por meio do sistema de arquivos LittleFS.

Cada sessão é registrada em um arquivo CSV independente, permitindo sua transferência para um computador e posterior análise em ferramentas como Excel, Origin ou Python.

Os arquivos possuem as seguintes colunas:

| Coluna | Descrição |
|---|---|
| `sessao` | Identificador da sessão |
| `ponto` | Número sequencial da medição |
| `tempo_ms` | Tempo decorrido desde o início da aquisição, em milissegundos |
| `temperatura_C` | Temperatura medida, em °C |
| `status` | Estado ou validade da medição |

Os arquivos podem ser baixados diretamente pela interface web.

## 7. Configuração e utilização

### Ambiente de desenvolvimento

O firmware foi desenvolvido utilizando:

- Arduino IDE;
- Plataforma Arduino-ESP32;
- Placa ESP32-S3 DevKitC-1.

É necessário instalar o suporte às placas ESP32 na Arduino IDE e selecionar uma configuração compatível com a placa utilizada.

O projeto utiliza as bibliotecas:

- `Arduino.h`;
- `LittleFS.h`;
- `WiFi.h`;
- `WebServer.h`;
- Bibliotecas padrão de C/C++ disponibilizadas pelo ambiente Arduino.

As funcionalidades de comunicação com o MAX6675 são implementadas diretamente no firmware.

### Configuração da rede

Antes de compilar o firmware, configure o nome e a senha da rede Wi-Fi criada pelo ESP32-S3.

**Importante:** não publique senhas reais no repositório. Utilize valores de exemplo no código disponibilizado publicamente e mantenha suas credenciais apenas na cópia local.

### Gravação do firmware

1. Abra o arquivo `.ino` na Arduino IDE.
2. Selecione a placa ESP32-S3 correspondente.
3. Confira a configuração da partição de memória, que deve disponibilizar espaço para o LittleFS.
4. Compile o programa.
5. Conecte o ESP32-S3 ao computador e carregue o firmware.

Após a gravação, o sistema estará pronto para inicialização e utilização.

## 8. Testes experimentais

O sistema foi submetido a um teste em condições reais de utilização, durante um tratamento térmico em forno.

Os dados adquiridos foram organizados em um gráfico e comparados com registros manuais obtidos anteriormente em outro ensaio.

Os valores apresentaram comportamento concordante, indicando que o sistema foi capaz de acompanhar satisfatoriamente a evolução da temperatura durante o experimento.

Essa comparação constitui uma verificação inicial de funcionamento, não uma calibração metrológica do sistema.

## 9. Limitações e trabalhos futuros

Entre as possíveis melhorias para versões futuras estão:

- Comparação simultânea com instrumentos de referência;
- Avaliação da incerteza das medições;
- Implementação de novos recursos de visualização;
- Otimização do armazenamento e da recuperação dos dados;
- Expansão das funcionalidades de análise das sessões.

O sistema foi desenvolvido para aquisição e monitoramento, não realizando o controle do aquecimento do forno nem substituindo seus dispositivos de segurança.

## 10. Repositório

O código-fonte e a documentação do projeto estão disponíveis publicamente em:

[https://github.com/betinabrun/sistema-aquisicao-termica-ESP32](https://github.com/betinabrun/sistema-aquisicao-termica-ESP32)

---

**Projeto acadêmico desenvolvido no contexto de Engenharia Física — Escola de Engenharia de Lorena (EEL-USP).**
