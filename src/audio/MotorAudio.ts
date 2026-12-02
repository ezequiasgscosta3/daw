import { NativeModules } from 'react-native';

export type TimbreLocal = {
  nome: string;
  caminho: string;
  formato: 'sf2' | 'sfz';
};

type ModuloMotorAudio = {
  importarPastaTimbres(): Promise<TimbreLocal[]>;
  listarTimbres(): Promise<TimbreLocal[]>;
  carregarTimbre(caminho: string): Promise<void>;
  tocarNota(nota: number, velocidade: number): void;
  soltarNota(nota: number): void;
};

const moduloNativo = NativeModules.MotorAudio as ModuloMotorAudio | undefined;

function obterModulo(): ModuloMotorAudio {
  if (!moduloNativo) {
    throw new Error('O motor de áudio está disponível somente no aplicativo Android.');
  }
  return moduloNativo;
}

export function importarPastaTimbres(): Promise<TimbreLocal[]> {
  try {
    return obterModulo().importarPastaTimbres();
  } catch (erro) {
    return Promise.reject(erro);
  }
}

export function listarTimbres(): Promise<TimbreLocal[]> {
  try {
    return obterModulo().listarTimbres();
  } catch (erro) {
    return Promise.reject(erro);
  }
}

export function carregarTimbre(caminho: string): Promise<void> {
  try {
    return obterModulo().carregarTimbre(caminho);
  } catch (erro) {
    return Promise.reject(erro);
  }
}

export function tocarNota(nota: number, velocidade = 100): void {
  obterModulo().tocarNota(nota, velocidade);
}

export function soltarNota(nota: number): void {
  obterModulo().soltarNota(nota);
}

export function motorAudioDisponivel(): boolean {
  return moduloNativo !== undefined;
}
