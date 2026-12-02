#include <oboe/Oboe.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <memory>
#include <mutex>
#include <sstream>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include <jni.h>

#define TSF_IMPLEMENTATION
#include "tsf.h"

namespace {

constexpr int kMaxVoices = 64;
constexpr std::size_t kEventQueueSize = 1024;
constexpr float kPi = 3.14159265358979323846f;

enum class TipoEvento : std::uint8_t { NotaLigada, NotaSolta };

struct EventoNota {
  TipoEvento tipo;
  int nota;
  int velocidade;
};

template <std::size_t Tamanho>
class FilaEventos {
  static_assert((Tamanho & (Tamanho - 1)) == 0);

  struct Celula {
    std::atomic<std::size_t> sequencia;
    EventoNota evento{};
  };

 public:
  FilaEventos() {
    for (std::size_t i = 0; i < Tamanho; ++i) {
      celulas_[i].sequencia.store(i, std::memory_order_relaxed);
    }
  }

  bool inserir(const EventoNota& evento) {
    Celula* celula;
    std::size_t posicao = escrita_.load(std::memory_order_relaxed);
    for (;;) {
      celula = &celulas_[posicao & (Tamanho - 1)];
      const auto sequencia =
          celula->sequencia.load(std::memory_order_acquire);
      const auto diferenca =
          static_cast<std::intptr_t>(sequencia) -
          static_cast<std::intptr_t>(posicao);
      if (diferenca == 0) {
        if (escrita_.compare_exchange_weak(
                posicao, posicao + 1, std::memory_order_relaxed)) {
          break;
        }
      } else if (diferenca < 0) {
        return false;
      } else {
        posicao = escrita_.load(std::memory_order_relaxed);
      }
    }

    celula->evento = evento;
    celula->sequencia.store(posicao + 1, std::memory_order_release);
    return true;
  }

  bool retirar(EventoNota& evento) {
    Celula* celula;
    std::size_t posicao = leitura_.load(std::memory_order_relaxed);
    for (;;) {
      celula = &celulas_[posicao & (Tamanho - 1)];
      const auto sequencia =
          celula->sequencia.load(std::memory_order_acquire);
      const auto diferenca =
          static_cast<std::intptr_t>(sequencia) -
          static_cast<std::intptr_t>(posicao + 1);
      if (diferenca == 0) {
        if (leitura_.compare_exchange_weak(
                posicao, posicao + 1, std::memory_order_relaxed)) {
          break;
        }
      } else if (diferenca < 0) {
        return false;
      } else {
        posicao = leitura_.load(std::memory_order_relaxed);
      }
    }

    evento = celula->evento;
    celula->sequencia.store(posicao + Tamanho, std::memory_order_release);
    return true;
  }

 private:
  std::array<Celula, Tamanho> celulas_{};
  alignas(64) std::atomic<std::size_t> escrita_{0};
  alignas(64) std::atomic<std::size_t> leitura_{0};
};

struct Amostra {
  std::vector<float> esquerda;
  std::vector<float> direita;
  int taxaAmostragem = 0;
};

struct RegiaoSfz {
  std::shared_ptr<const Amostra> amostra;
  int notaMinima = 0;
  int notaMaxima = 127;
  int notaRaiz = 60;
  std::size_t inicioLoop = 0;
  std::size_t fimLoop = 0;
  float ganho = 1.0f;
  float tempoSoltura = 0.15f;
};

struct VozSfz {
  bool ativa = false;
  bool solta = false;
  int nota = 0;
  std::size_t regiao = 0;
  double posicao = 0.0;
  double passo = 1.0;
  float velocidade = 0.0f;
  float envelope = 0.0f;
};

struct VozSintetizador {
  bool ativa = false;
  bool solta = false;
  int nota = 0;
  float fase = 0.0f;
  float frequencia = 0.0f;
  float velocidade = 0.0f;
  float envelope = 0.0f;
};

bool lerU16(const std::vector<std::uint8_t>& dados, std::size_t posicao,
            std::uint16_t& valor) {
  if (posicao + 2 > dados.size()) return false;
  valor = static_cast<std::uint16_t>(dados[posicao]) |
          (static_cast<std::uint16_t>(dados[posicao + 1]) << 8);
  return true;
}

bool lerU32(const std::vector<std::uint8_t>& dados, std::size_t posicao,
            std::uint32_t& valor) {
  if (posicao + 4 > dados.size()) return false;
  valor = static_cast<std::uint32_t>(dados[posicao]) |
          (static_cast<std::uint32_t>(dados[posicao + 1]) << 8) |
          (static_cast<std::uint32_t>(dados[posicao + 2]) << 16) |
          (static_cast<std::uint32_t>(dados[posicao + 3]) << 24);
  return true;
}

float decodificarAmostra(const std::uint8_t* dados, int bits,
                         std::uint16_t formato) {
  if (formato == 3 && bits == 32) {
    float valor;
    std::memcpy(&valor, dados, sizeof(valor));
    return std::clamp(valor, -1.0f, 1.0f);
  }
  if (formato != 1) return 0.0f;

  if (bits == 16) {
    const auto valor = static_cast<std::int16_t>(
        static_cast<std::uint16_t>(dados[0]) |
        (static_cast<std::uint16_t>(dados[1]) << 8));
    return static_cast<float>(valor) / 32768.0f;
  }
  if (bits == 24) {
    std::int32_t valor = static_cast<std::int32_t>(dados[0]) |
                         (static_cast<std::int32_t>(dados[1]) << 8) |
                         (static_cast<std::int32_t>(dados[2]) << 16);
    if (valor & 0x800000) valor |= ~0xffffff;
    return static_cast<float>(valor) / 8388608.0f;
  }
  if (bits == 32) {
    const auto valor = static_cast<std::int32_t>(
        static_cast<std::uint32_t>(dados[0]) |
        (static_cast<std::uint32_t>(dados[1]) << 8) |
        (static_cast<std::uint32_t>(dados[2]) << 16) |
        (static_cast<std::uint32_t>(dados[3]) << 24));
    return static_cast<float>(valor) / 2147483648.0f;
  }
  return 0.0f;
}

std::shared_ptr<const Amostra> carregarWav(const std::string& caminho) {
  std::ifstream arquivo(caminho, std::ios::binary | std::ios::ate);
  if (!arquivo) return {};
  const auto tamanho = arquivo.tellg();
  if (tamanho < 44 || tamanho > 512LL * 1024LL * 1024LL) return {};

  std::vector<std::uint8_t> dados(static_cast<std::size_t>(tamanho));
  arquivo.seekg(0);
  arquivo.read(reinterpret_cast<char*>(dados.data()),
               static_cast<std::streamsize>(tamanho));
  if (!arquivo || std::memcmp(dados.data(), "RIFF", 4) != 0 ||
      std::memcmp(dados.data() + 8, "WAVE", 4) != 0) {
    return {};
  }

  std::uint16_t formato = 0;
  std::uint16_t canais = 0;
  std::uint16_t bits = 0;
  std::uint32_t taxa = 0;
  std::size_t inicioDados = 0;
  std::size_t tamanhoDados = 0;
  for (std::size_t posicao = 12; posicao + 8 <= dados.size();) {
    std::uint32_t tamanhoBloco = 0;
    if (!lerU32(dados, posicao + 4, tamanhoBloco)) return {};
    const std::size_t inicioBloco = posicao + 8;
    if (inicioBloco + tamanhoBloco > dados.size()) return {};

    if (std::memcmp(dados.data() + posicao, "fmt ", 4) == 0 &&
        tamanhoBloco >= 16) {
      if (!lerU16(dados, inicioBloco, formato) ||
          !lerU16(dados, inicioBloco + 2, canais) ||
          !lerU32(dados, inicioBloco + 4, taxa) ||
          !lerU16(dados, inicioBloco + 14, bits)) {
        return {};
      }
    } else if (std::memcmp(dados.data() + posicao, "data", 4) == 0) {
      inicioDados = inicioBloco;
      tamanhoDados = tamanhoBloco;
    }
    posicao = inicioBloco + tamanhoBloco + (tamanhoBloco & 1);
  }

  if ((formato != 1 && formato != 3) || canais == 0 || canais > 2 ||
      taxa == 0 || inicioDados == 0 || tamanhoDados == 0 ||
      (bits != 16 && bits != 24 && bits != 32) ||
      (formato == 3 && bits != 32)) {
    return {};
  }

  const std::size_t bytesPorAmostra = bits / 8;
  const std::size_t bytesPorQuadro = bytesPorAmostra * canais;
  const std::size_t quadros = tamanhoDados / bytesPorQuadro;
  if (quadros == 0) return {};

  auto amostra = std::make_shared<Amostra>();
  amostra->taxaAmostragem = static_cast<int>(taxa);
  amostra->esquerda.resize(quadros);
  amostra->direita.resize(quadros);
  for (std::size_t i = 0; i < quadros; ++i) {
    const auto* quadro = dados.data() + inicioDados + i * bytesPorQuadro;
    amostra->esquerda[i] =
        decodificarAmostra(quadro, bits, formato);
    amostra->direita[i] =
        canais == 2
            ? decodificarAmostra(quadro + bytesPorAmostra, bits, formato)
            : amostra->esquerda[i];
  }
  return amostra;
}

std::vector<std::pair<std::string, std::string>> lerOperadores(
    const std::string& linha) {
  std::vector<std::pair<std::string, std::string>> resultado;
  std::size_t posicao = 0;
  while (posicao < linha.size()) {
    while (posicao < linha.size() &&
           std::isspace(static_cast<unsigned char>(linha[posicao]))) {
      ++posicao;
    }
    if (posicao >= linha.size()) break;
    if (linha[posicao] == '<') {
      const auto fim = linha.find('>', posicao + 1);
      if (fim == std::string::npos) break;
      resultado.emplace_back("section", linha.substr(posicao + 1, fim - posicao - 1));
      posicao = fim + 1;
      continue;
    }

    const auto igual = linha.find('=', posicao);
    if (igual == std::string::npos) break;
    std::string chave = linha.substr(posicao, igual - posicao);
    while (!chave.empty() &&
           std::isspace(static_cast<unsigned char>(chave.back()))) {
      chave.pop_back();
    }
    posicao = igual + 1;

    std::string valor;
    if (posicao < linha.size() &&
        (linha[posicao] == '"' || linha[posicao] == '\'')) {
      const char aspas = linha[posicao++];
      const auto fim = linha.find(aspas, posicao);
      if (fim == std::string::npos) break;
      valor = linha.substr(posicao, fim - posicao);
      posicao = fim + 1;
    } else {
      const auto fim = linha.find_first_of(" \t\r\n", posicao);
      valor = linha.substr(posicao, fim == std::string::npos
                                        ? std::string::npos
                                        : fim - posicao);
      posicao = fim == std::string::npos ? linha.size() : fim;
    }
    resultado.emplace_back(std::move(chave), std::move(valor));
  }
  return resultado;
}

int converterNota(const std::string& valor, int padrao) {
  try {
    std::size_t consumidos = 0;
    const int numero = std::stoi(valor, &consumidos);
    if (consumidos == valor.size()) return std::clamp(numero, 0, 127);
  } catch (...) {
  }

  if (valor.size() < 2) return padrao;
  const char nota = static_cast<char>(
      std::toupper(static_cast<unsigned char>(valor[0])));
  int semitom = -1;
  switch (nota) {
    case 'C': semitom = 0; break;
    case 'D': semitom = 2; break;
    case 'E': semitom = 4; break;
    case 'F': semitom = 5; break;
    case 'G': semitom = 7; break;
    case 'A': semitom = 9; break;
    case 'B': semitom = 11; break;
    default: return padrao;
  }

  std::size_t posicaoOitava = 1;
  if (posicaoOitava < valor.size() &&
      (valor[posicaoOitava] == '#' || valor[posicaoOitava] == 'b')) {
    semitom += valor[posicaoOitava] == '#' ? 1 : -1;
    ++posicaoOitava;
  }
  try {
    const int oitava = std::stoi(valor.substr(posicaoOitava));
    return std::clamp((oitava + 1) * 12 + semitom, 0, 127);
  } catch (...) {
    return padrao;
  }
}

float lerNumero(const std::map<std::string, std::string>& operadores,
                const std::string& chave, float padrao) {
  const auto encontrado = operadores.find(chave);
  if (encontrado == operadores.end()) return padrao;
  try {
    return std::stof(encontrado->second);
  } catch (...) {
    return padrao;
  }
}

std::filesystem::path raizImportada(const std::filesystem::path& caminhoSfz) {
  auto raiz = caminhoSfz.parent_path();
  while (!raiz.empty() && raiz != raiz.root_path() &&
         raiz.parent_path().filename() != "timbres") {
    raiz = raiz.parent_path();
  }
  return raiz;
}

bool carregarSfz(const std::string& caminho,
                 std::vector<RegiaoSfz>& regioes) {
  std::ifstream arquivo(caminho);
  if (!arquivo) return false;

  std::map<std::string, std::string> globais;
  std::map<std::string, std::string> grupo;
  std::map<std::string, std::string> regiaoAtual;
  std::string secao;
  std::string caminhoPadrao;
  bool haRegiao = false;
  const std::filesystem::path caminhoSfz(caminho);
  const auto raiz = raizImportada(caminhoSfz);
  std::unordered_map<std::string, std::shared_ptr<const Amostra>> cache;

  const auto concluirRegiao = [&]() {
    if (!haRegiao) return;
    haRegiao = false;
    const auto operadorAmostra = regiaoAtual.find("sample");
    if (operadorAmostra == regiaoAtual.end()) return;

    auto caminhoAmostra =
        caminhoSfz.parent_path() / caminhoPadrao / operadorAmostra->second;
    caminhoAmostra = caminhoAmostra.lexically_normal();
    const auto raizTexto = raiz.lexically_normal().string();
    const auto amostraTexto = caminhoAmostra.string();
    if (amostraTexto.compare(0, raizTexto.size(), raizTexto) != 0 ||
        (amostraTexto.size() > raizTexto.size() &&
         amostraTexto[raizTexto.size()] != '/')) {
      return;
    }

    std::shared_ptr<const Amostra> amostra;
    const auto caminhoChave = caminhoAmostra.string();
    const auto amostraCacheada = cache.find(caminhoChave);
    if (amostraCacheada != cache.end()) {
      amostra = amostraCacheada->second;
    } else {
      amostra = carregarWav(caminhoChave);
      if (amostra) cache.emplace(caminhoChave, amostra);
    }
    if (!amostra) return;

    RegiaoSfz nova;
    nova.amostra = std::move(amostra);
    const auto chave = regiaoAtual.find("key");
    const int notaChave =
        chave == regiaoAtual.end() ? 60 : converterNota(chave->second, 60);
    nova.notaMinima = chave == regiaoAtual.end()
                          ? converterNota(regiaoAtual["lokey"], 0)
                          : notaChave;
    nova.notaMaxima = chave == regiaoAtual.end()
                          ? converterNota(regiaoAtual["hikey"], 127)
                          : notaChave;
    if (regiaoAtual.find("lokey") != regiaoAtual.end()) {
      nova.notaMinima = converterNota(regiaoAtual["lokey"], nova.notaMinima);
    }
    if (regiaoAtual.find("hikey") != regiaoAtual.end()) {
      nova.notaMaxima = converterNota(regiaoAtual["hikey"], nova.notaMaxima);
    }
    const auto raizNota = regiaoAtual.find("pitch_keycenter");
    nova.notaRaiz = raizNota == regiaoAtual.end()
                        ? notaChave
                        : converterNota(raizNota->second, notaChave);
    nova.ganho = std::pow(10.0f, lerNumero(regiaoAtual, "volume", 0.0f) / 20.0f);
    nova.tempoSoltura =
        std::clamp(lerNumero(regiaoAtual, "ampeg_release", 0.15f), 0.01f, 10.0f);

    const auto modoLoop = regiaoAtual.find("loop_mode");
    if (modoLoop != regiaoAtual.end() && modoLoop->second != "no_loop") {
      nova.inicioLoop = static_cast<std::size_t>(
          std::max(0.0f, lerNumero(regiaoAtual, "loop_start", 0.0f)));
      nova.fimLoop = static_cast<std::size_t>(
          std::max(0.0f, lerNumero(
                             regiaoAtual, "loop_end",
                             static_cast<float>(nova.amostra->esquerda.size()))));
      if (nova.fimLoop <= nova.inicioLoop ||
          nova.fimLoop > nova.amostra->esquerda.size()) {
        nova.inicioLoop = 0;
        nova.fimLoop = 0;
      }
    }
    regioes.push_back(std::move(nova));
  };

  std::string linha;
  while (std::getline(arquivo, linha)) {
    const auto comentario = linha.find("//");
    if (comentario != std::string::npos) linha.resize(comentario);
    for (const auto& [chave, valor] : lerOperadores(linha)) {
      if (chave == "section") {
        if (valor == "region") {
          concluirRegiao();
          regiaoAtual = globais;
          for (const auto& [chave, valorGrupo] : grupo) {
            regiaoAtual[chave] = valorGrupo;
          }
          secao = valor;
          haRegiao = true;
        } else {
          concluirRegiao();
          secao = valor;
          if (valor == "group") grupo.clear();
        }
      } else if (chave == "default_path") {
        caminhoPadrao = valor;
      } else if (secao == "global") {
        globais[chave] = valor;
      } else if (secao == "group") {
        grupo[chave] = valor;
      } else if (secao == "region" && haRegiao) {
        regiaoAtual[chave] = valor;
      }
    }
  }
  concluirRegiao();
  return !regioes.empty();
}

class MotorAudio final : public oboe::AudioStreamDataCallback {
 public:
  ~MotorAudio() override { parar(); }

  bool iniciar() {
    std::lock_guard<std::mutex> trava(travaCicloVida_);
    return abrirFluxo();
  }

  bool carregarTimbre(const std::string& caminho) {
    auto extensao = std::filesystem::path(caminho).extension().string();
    std::transform(extensao.begin(), extensao.end(), extensao.begin(),
                   [](unsigned char caractere) {
                     return static_cast<char>(std::tolower(caractere));
                   });
    tsf* novoSoundFont = nullptr;
    std::vector<RegiaoSfz> novasRegioes;
    TipoMotor novoTipo = TipoMotor::Oscilador;

    if (extensao == ".sf2") {
      novoSoundFont = tsf_load_filename(caminho.c_str());
      if (!novoSoundFont || tsf_get_presetcount(novoSoundFont) == 0 ||
          !tsf_set_max_voices(novoSoundFont, kMaxVoices)) {
        if (novoSoundFont) tsf_close(novoSoundFont);
        return false;
      }
      novoTipo = TipoMotor::SoundFont;
    } else if (extensao == ".sfz") {
      if (!carregarSfz(caminho, novasRegioes)) return false;
      novoTipo = TipoMotor::Sfz;
    } else {
      return false;
    }

    std::lock_guard<std::mutex> trava(travaCicloVida_);
    fecharFluxo();
    if (soundFont_) tsf_close(soundFont_);
    soundFont_ = novoSoundFont;
    regioes_ = std::move(novasRegioes);
    tipo_ = novoTipo;
    limparVozes();
    return abrirFluxo();
  }

  void tocarNota(int nota, int velocidade) {
    eventos_.inserir(
        {TipoEvento::NotaLigada, std::clamp(nota, 0, 127),
         std::clamp(velocidade, 1, 127)});
  }

  void soltarNota(int nota) {
    eventos_.inserir(
        {TipoEvento::NotaSolta, std::clamp(nota, 0, 127), 0});
  }

  void pausar() {
    std::lock_guard<std::mutex> trava(travaCicloVida_);
    if (fluxo_ && !pausado_) {
      fluxo_->requestStop();
      pausado_ = true;
    }
  }

  bool retomar() {
    std::lock_guard<std::mutex> trava(travaCicloVida_);
    if (fluxo_ && pausado_ &&
        fluxo_->requestStart() != oboe::Result::OK) {
      fecharFluxo();
      if (!abrirFluxo()) return false;
    } else if (!fluxo_) {
      if (!abrirFluxo()) return false;
    }
    pausado_ = false;
    return static_cast<bool>(fluxo_);
  }

  void parar() {
    std::lock_guard<std::mutex> trava(travaCicloVida_);
    fecharFluxo();
    if (soundFont_) {
      tsf_close(soundFont_);
      soundFont_ = nullptr;
    }
    regioes_.clear();
  }

  oboe::DataCallbackResult onAudioReady(oboe::AudioStream*, void* dados,
                                        int32_t quadros) override {
    auto* saida = static_cast<float*>(dados);
    std::fill(saida, saida + quadros * 2, 0.0f);

    EventoNota evento{};
    while (eventos_.retirar(evento)) processarEvento(evento);

    if (tipo_ == TipoMotor::SoundFont && soundFont_) {
      tsf_render_float(soundFont_, saida, quadros, 0);
    } else if (tipo_ == TipoMotor::Sfz) {
      renderizarSfz(saida, quadros);
    } else {
      renderizarOscilador(saida, quadros);
    }

    for (int32_t i = 0; i < quadros * 2; ++i) {
      saida[i] = std::clamp(saida[i], -1.0f, 1.0f);
    }
    return oboe::DataCallbackResult::Continue;
  }

 private:
  enum class TipoMotor { Oscilador, SoundFont, Sfz };

  bool abrirFluxo() {
    if (fluxo_) return true;
    const auto abrir = [this](oboe::SharingMode modo) {
      oboe::AudioStreamBuilder construtor;
      construtor.setDirection(oboe::Direction::Output)
          ->setPerformanceMode(oboe::PerformanceMode::LowLatency)
          ->setSharingMode(modo)
          ->setFormat(oboe::AudioFormat::Float)
          ->setChannelCount(oboe::ChannelCount::Stereo)
          ->setUsage(oboe::Usage::Media)
          ->setDataCallback(this);
      if (construtor.openStream(fluxo_) != oboe::Result::OK) return false;
      taxaAmostragem_ = fluxo_->getSampleRate();
      if (soundFont_) {
        tsf_set_output(soundFont_, TSF_STEREO_INTERLEAVED, taxaAmostragem_, -6.0f);
      }
      if (fluxo_->requestStart() != oboe::Result::OK) {
        fecharFluxo();
        return false;
      }
      return true;
    };

    return abrir(oboe::SharingMode::Exclusive) ||
           abrir(oboe::SharingMode::Shared);
  }

  void fecharFluxo() {
    if (!fluxo_) return;
    fluxo_->requestStop();
    fluxo_->close();
    fluxo_.reset();
    pausado_ = false;
  }

  void processarEvento(const EventoNota& evento) {
    if (tipo_ == TipoMotor::SoundFont && soundFont_) {
      if (evento.tipo == TipoEvento::NotaLigada) {
        tsf_note_on(soundFont_, 0, evento.nota,
                    static_cast<float>(evento.velocidade) / 127.0f);
      } else {
        tsf_note_off(soundFont_, 0, evento.nota);
      }
      return;
    }

    if (evento.tipo == TipoEvento::NotaLigada) {
      if (tipo_ == TipoMotor::Sfz) {
        for (std::size_t i = 0; i < regioes_.size(); ++i) {
          const auto& regiao = regioes_[i];
          if (evento.nota < regiao.notaMinima ||
              evento.nota > regiao.notaMaxima) {
            continue;
          }
          auto& voz = obterVozSfz();
          voz = {};
          voz.ativa = true;
          voz.nota = evento.nota;
          voz.regiao = i;
            voz.passo =
                std::pow(2.0, (evento.nota - regiao.notaRaiz) / 12.0) *
                regiao.amostra->taxaAmostragem / taxaAmostragem_;
          voz.velocidade = static_cast<float>(evento.velocidade) / 127.0f;
          continue;
        }
      } else {
        auto& voz = obterVozOscilador();
        voz = {};
        voz.ativa = true;
        voz.nota = evento.nota;
        voz.frequencia =
            440.0f * std::pow(2.0f, (evento.nota - 69) / 12.0f);
        voz.velocidade = static_cast<float>(evento.velocidade) / 127.0f;
      }
    } else {
      for (auto& voz : vozesSfz_) {
        if (voz.ativa && voz.nota == evento.nota) voz.solta = true;
      }
      for (auto& voz : vozesOscilador_) {
        if (voz.ativa && voz.nota == evento.nota) voz.solta = true;
      }
    }
  }

  VozSfz& obterVozSfz() {
    for (std::size_t tentativa = 0; tentativa < vozesSfz_.size(); ++tentativa) {
      auto& voz = vozesSfz_[(proximaVozSfz_ + tentativa) % vozesSfz_.size()];
      if (!voz.ativa) {
        proximaVozSfz_ =
            (proximaVozSfz_ + tentativa + 1) % vozesSfz_.size();
        return voz;
      }
    }
    auto& voz = vozesSfz_[proximaVozSfz_];
    proximaVozSfz_ = (proximaVozSfz_ + 1) % vozesSfz_.size();
    return voz;
  }

  VozSintetizador& obterVozOscilador() {
    for (std::size_t tentativa = 0;
         tentativa < vozesOscilador_.size(); ++tentativa) {
      auto& voz = vozesOscilador_[
          (proximaVozOscilador_ + tentativa) % vozesOscilador_.size()];
      if (!voz.ativa) {
        proximaVozOscilador_ =
            (proximaVozOscilador_ + tentativa + 1) % vozesOscilador_.size();
        return voz;
      }
    }
    auto& voz = vozesOscilador_[proximaVozOscilador_];
    proximaVozOscilador_ =
        (proximaVozOscilador_ + 1) % vozesOscilador_.size();
    return voz;
  }

  void renderizarSfz(float* saida, int32_t quadros) {
    if (taxaAmostragem_ <= 0) return;
    const float ataquePorQuadro = 1.0f / (taxaAmostragem_ * 0.005f);
    for (int32_t quadro = 0; quadro < quadros; ++quadro) {
      for (auto& voz : vozesSfz_) {
        if (!voz.ativa || voz.regiao >= regioes_.size()) continue;
        const auto& regiao = regioes_[voz.regiao];
        const auto& amostra = *regiao.amostra;
        const auto total = amostra.esquerda.size();
        auto indice = static_cast<std::size_t>(voz.posicao);
        if (indice >= total) {
          if (regiao.fimLoop > regiao.inicioLoop) {
            const auto extensao = regiao.fimLoop - regiao.inicioLoop;
            voz.posicao = regiao.inicioLoop +
                          std::fmod(voz.posicao - regiao.inicioLoop,
                                    static_cast<double>(extensao));
            indice = static_cast<std::size_t>(voz.posicao);
          } else {
            voz.ativa = false;
            continue;
          }
        }

        const auto proximo = std::min(indice + 1, total - 1);
        const float fracao = static_cast<float>(voz.posicao - indice);
        const float esquerda =
            amostra.esquerda[indice] * (1.0f - fracao) +
            amostra.esquerda[proximo] * fracao;
        const float direita =
            amostra.direita[indice] * (1.0f - fracao) +
            amostra.direita[proximo] * fracao;
        if (voz.solta) {
          voz.envelope -=
              1.0f / (regiao.tempoSoltura * taxaAmostragem_);
          if (voz.envelope <= 0.0f) {
            voz.ativa = false;
            continue;
          }
        } else {
          voz.envelope = std::min(1.0f, voz.envelope + ataquePorQuadro);
        }

        const float ganho = regiao.ganho * voz.velocidade * voz.envelope;
        saida[quadro * 2] += esquerda * ganho;
        saida[quadro * 2 + 1] += direita * ganho;
        voz.posicao += voz.passo;
        if (regiao.fimLoop > regiao.inicioLoop &&
            voz.posicao >= regiao.fimLoop) {
          const auto extensao = regiao.fimLoop - regiao.inicioLoop;
          voz.posicao = regiao.inicioLoop +
                        std::fmod(voz.posicao - regiao.inicioLoop,
                                  static_cast<double>(extensao));
        }
      }
    }
  }

  void renderizarOscilador(float* saida, int32_t quadros) {
    if (taxaAmostragem_ <= 0) return;
    const float ataquePorQuadro = 1.0f / (taxaAmostragem_ * 0.005f);
    const float solturaPorQuadro = 1.0f / (taxaAmostragem_ * 0.12f);
    for (int32_t quadro = 0; quadro < quadros; ++quadro) {
      float mistura = 0.0f;
      for (auto& voz : vozesOscilador_) {
        if (!voz.ativa) continue;
        if (voz.solta) {
          voz.envelope -= solturaPorQuadro;
          if (voz.envelope <= 0.0f) {
            voz.ativa = false;
            continue;
          }
        } else {
          voz.envelope = std::min(1.0f, voz.envelope + ataquePorQuadro);
        }
        mistura += std::sin(voz.fase) * voz.envelope * voz.velocidade * 0.12f;
        voz.fase += 2.0f * kPi * voz.frequencia / taxaAmostragem_;
        if (voz.fase >= 2.0f * kPi) voz.fase -= 2.0f * kPi;
      }
      saida[quadro * 2] += mistura;
      saida[quadro * 2 + 1] += mistura;
    }
  }

  void limparVozes() {
    vozesSfz_.fill({});
    vozesOscilador_.fill({});
    proximaVozSfz_ = 0;
    proximaVozOscilador_ = 0;
  }

  std::mutex travaCicloVida_;
  std::shared_ptr<oboe::AudioStream> fluxo_;
  FilaEventos<kEventQueueSize> eventos_;
  tsf* soundFont_ = nullptr;
  std::vector<RegiaoSfz> regioes_;
  std::array<VozSfz, kMaxVoices> vozesSfz_{};
  std::array<VozSintetizador, kMaxVoices> vozesOscilador_{};
  std::size_t proximaVozSfz_ = 0;
  std::size_t proximaVozOscilador_ = 0;
  int taxaAmostragem_ = 0;
  bool pausado_ = false;
  TipoMotor tipo_ = TipoMotor::Oscilador;
};

MotorAudio motor;

std::string obterTexto(JNIEnv* ambiente, jstring texto) {
  if (!texto) return {};
  const char* caracteres = ambiente->GetStringUTFChars(texto, nullptr);
  if (!caracteres) return {};
  std::string resultado(caracteres);
  ambiente->ReleaseStringUTFChars(texto, caracteres);
  return resultado;
}

}  // namespace

extern "C" JNIEXPORT jboolean JNICALL
Java_com_tempsampler_MotorAudioModule_nativeCarregarTimbre(
    JNIEnv* ambiente, jobject, jstring caminho) {
  return motor.carregarTimbre(obterTexto(ambiente, caminho)) ? JNI_TRUE
                                                            : JNI_FALSE;
}

extern "C" JNIEXPORT jboolean JNICALL
Java_com_tempsampler_MotorAudioModule_nativeIniciar(JNIEnv*, jobject) {
  return motor.iniciar() ? JNI_TRUE : JNI_FALSE;
}

extern "C" JNIEXPORT void JNICALL
Java_com_tempsampler_MotorAudioModule_nativeTocarNota(JNIEnv*, jobject,
                                                       jint nota,
                                                       jint velocidade) {
  motor.tocarNota(nota, velocidade);
}

extern "C" JNIEXPORT void JNICALL
Java_com_tempsampler_MotorAudioModule_nativeSoltarNota(JNIEnv*, jobject,
                                                        jint nota) {
  motor.soltarNota(nota);
}

extern "C" JNIEXPORT void JNICALL
Java_com_tempsampler_MotorAudioModule_nativePausar(JNIEnv*, jobject) {
  motor.pausar();
}

extern "C" JNIEXPORT jboolean JNICALL
Java_com_tempsampler_MotorAudioModule_nativeRetomar(JNIEnv*, jobject) {
  return motor.retomar() ? JNI_TRUE : JNI_FALSE;
}

extern "C" JNIEXPORT void JNICALL
Java_com_tempsampler_MotorAudioModule_nativeParar(JNIEnv*, jobject) {
  motor.parar();
}
