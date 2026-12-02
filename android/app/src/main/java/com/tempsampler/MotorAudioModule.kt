package com.tempsampler

import android.app.Activity
import android.content.Intent
import android.media.midi.MidiDevice
import android.media.midi.MidiDeviceInfo
import android.media.midi.MidiManager
import android.media.midi.MidiOutputPort
import android.media.midi.MidiReceiver
import android.os.Handler
import android.os.Looper
import android.util.Log
import androidx.documentfile.provider.DocumentFile
import com.facebook.react.bridge.ActivityEventListener
import com.facebook.react.bridge.Arguments
import com.facebook.react.bridge.Promise
import com.facebook.react.bridge.ReactApplicationContext
import com.facebook.react.bridge.ReactContextBaseJavaModule
import com.facebook.react.bridge.ReactMethod
import com.facebook.react.bridge.LifecycleEventListener
import java.io.File
import java.io.FileOutputStream
import java.io.IOException
import java.util.concurrent.Executors

class MotorAudioModule(
    private val contexto: ReactApplicationContext,
) : ReactContextBaseJavaModule(contexto), ActivityEventListener, LifecycleEventListener {

    private data class ConexaoMidi(
        val dispositivo: MidiDevice,
        val portas: List<MidiOutputPort>,
    )

    companion object {
        private const val PEDIDO_IMPORTACAO = 6412
        private const val ETIQUETA_LOG = "MotorAudio"
        private const val MAXIMO_ARQUIVO_BYTES = 512L * 1024L * 1024L
        private const val MAXIMO_IMPORTACAO_BYTES = 2L * 1024L * 1024L * 1024L
        private const val MAXIMO_ARQUIVOS = 2000
        private val EXTENSOES_SUPORTADAS = setOf("sf2", "sfz", "wav")

        init {
            System.loadLibrary("motoraudio")
        }
    }

    private val manipuladorPrincipal = Handler(Looper.getMainLooper())
    private val executorImportacao = Executors.newSingleThreadExecutor()
    private val gerenciadorMidi =
        contexto.getSystemService(MidiManager::class.java)
    private val conexoesMidi = mutableMapOf<Int, ConexaoMidi>()
    private val dispositivosPendentes = mutableSetOf<Int>()
    private var promessaImportacao: Promise? = null
    private var quantidadeArquivosCopiados = 0
    private var bytesCopiados = 0L

    private val receptorMidi = object : MidiReceiver() {
        private var estado = 0
        private var quantidadeDados = 0
        private var dadosNecessarios = 0
        private var primeiroDado = 0

        override fun onSend(msg: ByteArray, offset: Int, count: Int, timestamp: Long) {
            for (indice in offset until offset + count) {
                val byte = msg[indice].toInt() and 0xff
                if (byte >= 0xf8) continue

                if (byte and 0x80 != 0) {
                    estado = byte
                    quantidadeDados = 0
                    val tipo = estado and 0xf0
                    dadosNecessarios = if (tipo == 0xc0 || tipo == 0xd0) 1 else 2
                    continue
                }

                if (estado == 0 || dadosNecessarios == 0) continue
                if (quantidadeDados == 0) {
                    primeiroDado = byte
                    quantidadeDados = 1
                } else {
                    val tipo = estado and 0xf0
                    when {
                        tipo == 0x90 && byte > 0 ->
                            nativeTocarNota(primeiroDado, byte)
                        tipo == 0x80 || tipo == 0x90 ->
                            nativeSoltarNota(primeiroDado)
                    }
                    quantidadeDados = 0
                }
            }
        }
    }

    private val retornoMidi = object : MidiManager.DeviceCallback() {
        override fun onDeviceAdded(info: MidiDeviceInfo) {
            conectarTecladoMidi(info)
        }

        override fun onDeviceRemoved(info: MidiDeviceInfo) {
            desconectarTecladoMidi(info.id)
        }
    }

    override fun getName() = "MotorAudio"

    override fun initialize() {
        super.initialize()
        contexto.addActivityEventListener(this)
        contexto.addLifecycleEventListener(this)
        if (!nativeIniciar()) {
            Log.e(ETIQUETA_LOG, "Não foi possível iniciar o fluxo de saída de áudio.")
        }

        gerenciadorMidi?.let { gerenciador ->
            gerenciador.registerDeviceCallback(retornoMidi, manipuladorPrincipal)
            gerenciador.devices.forEach(::conectarTecladoMidi)
        }
    }

    @ReactMethod
    fun importarPastaTimbres(promise: Promise) {
        if (promessaImportacao != null) {
            promise.reject("IMPORTACAO_EM_ANDAMENTO", "Já existe uma importação em andamento.")
            return
        }

        val atividade = contexto.currentActivity
        if (atividade == null) {
            promise.reject("ATIVIDADE_INDISPONIVEL", "Não foi possível abrir o seletor de pastas.")
            return
        }

        promessaImportacao = promise
        val seletor = Intent(Intent.ACTION_OPEN_DOCUMENT_TREE).apply {
            addFlags(
                Intent.FLAG_GRANT_READ_URI_PERMISSION or
                    Intent.FLAG_GRANT_WRITE_URI_PERMISSION or
                    Intent.FLAG_GRANT_PERSISTABLE_URI_PERMISSION,
            )
        }

        try {
            atividade.startActivityForResult(seletor, PEDIDO_IMPORTACAO)
        } catch (erro: Exception) {
            promessaImportacao = null
            promise.reject("ERRO_AO_ABRIR_SELETOR", "Não foi possível abrir o seletor de pastas.", erro)
        }
    }

    @ReactMethod
    fun listarTimbres(promise: Promise) {
        executorImportacao.execute {
            try {
                val pastaTimbres = File(contexto.filesDir, "timbres")
                val timbres = if (pastaTimbres.exists()) {
                    pastaTimbres.walkTopDown()
                        .filter { it.isFile && it.extension.lowercase() in setOf("sf2", "sfz") }
                        .toList()
                } else {
                    emptyList()
                }
                promise.resolve(criarListaTimbres(timbres))
            } catch (erro: Exception) {
                promise.reject("ERRO_AO_LISTAR_TIMBRES", "Falha ao ler os timbres salvos no dispositivo.", erro)
            }
        }
    }

    @ReactMethod
    fun carregarTimbre(caminho: String, promise: Promise) {
        executorImportacao.execute {
            try {
                if (!nativeCarregarTimbre(caminho)) {
                    promise.reject(
                        "TIMBRE_INVALIDO",
                        "Não foi possível carregar o timbre. Verifique o arquivo SF2 ou SFZ e as amostras WAV.",
                    )
                } else {
                    promise.resolve(null)
                }
            } catch (erro: Exception) {
                promise.reject("ERRO_AO_CARREGAR_TIMBRE", "Falha ao carregar o timbre.", erro)
            }
        }
    }

    @ReactMethod
    fun tocarNota(nota: Int, velocidade: Int) {
        nativeTocarNota(nota, velocidade)
    }

    @ReactMethod
    fun soltarNota(nota: Int) {
        nativeSoltarNota(nota)
    }

    override fun onActivityResult(
        activity: Activity,
        requestCode: Int,
        resultCode: Int,
        data: Intent?,
    ) {
        if (requestCode != PEDIDO_IMPORTACAO) return
        val promise = promessaImportacao ?: return
        promessaImportacao = null

        val uri = data?.data
        if (resultCode != Activity.RESULT_OK || uri == null) {
            promise.resolve(Arguments.createArray())
            return
        }

        val permissoes = data.flags and
            (Intent.FLAG_GRANT_READ_URI_PERMISSION or Intent.FLAG_GRANT_WRITE_URI_PERMISSION)
        try {
            contexto.contentResolver.takePersistableUriPermission(uri, permissoes)
        } catch (_: SecurityException) {
            promise.reject("PERMISSAO_NEGADA", "O acesso à pasta selecionada foi negado.")
            return
        }

        executorImportacao.execute {
            try {
                val timbres = copiarPastaTimbres(uri)
                if (timbres.isEmpty()) {
                    promise.reject(
                        "NENHUM_TIMBRE_ENCONTRADO",
                        "A pasta precisa conter arquivos SF2 ou SFZ e, para SFZ, amostras WAV.",
                    )
                } else {
                    promise.resolve(criarListaTimbres(timbres))
                }
            } catch (erro: Exception) {
                promise.reject("ERRO_AO_IMPORTAR_TIMBRES", "Falha ao copiar os timbres para o armazenamento local.", erro)
            }
        }
    }

    override fun onNewIntent(intent: Intent) = Unit

    override fun onHostResume() {
        if (!nativeRetomar()) {
            Log.e(ETIQUETA_LOG, "Não foi possível retomar o fluxo de saída de áudio.")
        }
    }

    override fun onHostPause() {
        nativePausar()
    }

    override fun onHostDestroy() = Unit

    override fun invalidate() {
        gerenciadorMidi?.unregisterDeviceCallback(retornoMidi)
        conexoesMidi.keys.toList().forEach(::desconectarTecladoMidi)
        contexto.removeActivityEventListener(this)
        contexto.removeLifecycleEventListener(this)
        executorImportacao.shutdown()
        nativeParar()
        super.invalidate()
    }

    private fun conectarTecladoMidi(info: MidiDeviceInfo) {
        val gerenciador = gerenciadorMidi ?: return
        if (info.type != MidiDeviceInfo.TYPE_USB) return
        if (info.id in conexoesMidi || !dispositivosPendentes.add(info.id)) return

        gerenciador.openDevice(info, { dispositivo ->
            dispositivosPendentes.remove(info.id)
            if (dispositivo == null) return@openDevice

            val portas = info.ports
                .filter { it.type == MidiDeviceInfo.PortInfo.TYPE_OUTPUT }
                .mapNotNull { dispositivo.openOutputPort(it.portNumber) }

            if (portas.isEmpty()) {
                dispositivo.close()
                return@openDevice
            }

            portas.forEach { it.connect(receptorMidi) }
            conexoesMidi[info.id] = ConexaoMidi(dispositivo, portas)
        }, manipuladorPrincipal)
    }

    private fun desconectarTecladoMidi(id: Int) {
        dispositivosPendentes.remove(id)
        conexoesMidi.remove(id)?.let { conexao ->
            conexao.portas.forEach { porta ->
                porta.disconnect(receptorMidi)
                porta.close()
            }
            conexao.dispositivo.close()
        }
    }

    private fun copiarPastaTimbres(uri: android.net.Uri): List<File> {
        val pastaOrigem = DocumentFile.fromTreeUri(contexto, uri)
            ?: throw IOException("A pasta selecionada não pôde ser aberta.")
        val pastaDestino = File(
            contexto.filesDir,
            "timbres/importacao_${System.currentTimeMillis()}",
        )
        if (!pastaDestino.mkdirs()) {
            throw IOException("Não foi possível criar a pasta local de timbres.")
        }

        val importados = mutableListOf<File>()
        quantidadeArquivosCopiados = 0
        bytesCopiados = 0
        try {
            copiarDocumentos(pastaOrigem, pastaDestino, importados, 0)
        } catch (erro: Exception) {
            pastaDestino.deleteRecursively()
            throw erro
        }
        if (importados.isEmpty()) pastaDestino.deleteRecursively()
        return importados
    }

    private fun criarListaTimbres(timbres: List<File>) =
        Arguments.createArray().apply {
            timbres.forEach { timbre ->
                pushMap(
                    Arguments.createMap().apply {
                        putString("nome", timbre.nameWithoutExtension.ifBlank { timbre.name })
                        putString("caminho", timbre.absolutePath)
                        putString("formato", timbre.extension.lowercase())
                    },
                )
            }
        }

    private fun copiarDocumentos(
        origem: DocumentFile,
        destino: File,
        importados: MutableList<File>,
        profundidade: Int,
    ) {
        if (profundidade > 16) throw IOException("A pasta selecionada tem subpastas demais.")
        origem.listFiles().forEach { documento ->
            val nome = documento.name?.let(::File)?.name ?: return@forEach
            if (documento.isDirectory) {
                val subpasta = File(destino, nome)
                if (subpasta.mkdirs()) {
                    copiarDocumentos(documento, subpasta, importados, profundidade + 1)
                }
                return@forEach
            }

            val extensao = nome.substringAfterLast('.', "").lowercase()
            if (extensao !in EXTENSOES_SUPORTADAS) return@forEach
            quantidadeArquivosCopiados += 1
            if (quantidadeArquivosCopiados > MAXIMO_ARQUIVOS) {
                throw IOException("A pasta contém arquivos demais para importar.")
            }
            if (documento.length() > MAXIMO_ARQUIVO_BYTES) {
                throw IOException("O arquivo $nome excede o limite de 512 MB.")
            }

            val arquivoDestino = File(destino, nome)
            val entrada = contexto.contentResolver.openInputStream(documento.uri)
                ?: throw IOException("Não foi possível ler o arquivo $nome.")
            entrada.use { fluxoEntrada ->
                FileOutputStream(arquivoDestino).use { fluxoSaida ->
                    val buffer = ByteArray(DEFAULT_BUFFER_SIZE)
                    while (true) {
                        val quantidadeLida = fluxoEntrada.read(buffer)
                        if (quantidadeLida == -1) break
                        bytesCopiados += quantidadeLida
                        if (bytesCopiados > MAXIMO_IMPORTACAO_BYTES) {
                            throw IOException("A importação excede o limite de 2 GB.")
                        }
                        fluxoSaida.write(buffer, 0, quantidadeLida)
                    }
                }
            }
            if (extensao == "sf2" || extensao == "sfz") {
                importados.add(arquivoDestino)
            }
        }
    }

    private external fun nativeCarregarTimbre(caminho: String): Boolean
    private external fun nativeIniciar(): Boolean
    private external fun nativeTocarNota(nota: Int, velocidade: Int)
    private external fun nativeSoltarNota(nota: Int)
    private external fun nativePausar()
    private external fun nativeRetomar(): Boolean
    private external fun nativeParar()
}
