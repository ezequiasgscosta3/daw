import './global.css';
import React, { useEffect, useState } from 'react';
import { Alert, Platform, View } from 'react-native';
import type { TimbreLocal } from './src/audio/MotorAudio';
import {
  carregarTimbre,
  importarPastaTimbres,
  listarTimbres,
  motorAudioDisponivel,
  soltarNota,
  tocarNota,
} from './src/audio/MotorAudio';
import Cabecalho from './src/componentes/Header';
import Faixa from './src/componentes/Faixa';
import MenuLateral from './src/componentes/MenuLateral';
import MenuLateralEsquerdo from './src/componentes/MenuLateralEsquerdo';
import TecladoVirtual from './src/componentes/TecladoVirtual';
import LojaDeTimbre from './src/loja-de-timble/page';

export default function App() {
  const [menuAberto, setMenuAberto] = useState<'esquerdo' | 'direito' | null>(null);
  const [lojaAberta, setLojaAberta] = useState(false);
  const [timbresLocais, setTimbresLocais] = useState<TimbreLocal[]>([]);
  const [tecladoVirtualAberto, setTecladoVirtualAberto] = useState(false);

  useEffect(() => {
    if (Platform.OS !== 'android') return;
    let componenteAtivo = true;
    listarTimbres()
      .then(timbres => {
        if (componenteAtivo) setTimbresLocais(timbres);
      })
      .catch(erro => {
        if (componenteAtivo) {
          Alert.alert(
            'Erro ao carregar timbres',
            erro instanceof Error ? erro.message : String(erro),
          );
        }
      });
    return () => {
      componenteAtivo = false;
    };
  }, []);

  const importarTimbres = async () => {
    try {
      const timbresImportados = await importarPastaTimbres();
      setTimbresLocais(timbresExistentes => {
        const timbresPorCaminho = new Map(
          timbresExistentes.map(timbre => [timbre.caminho, timbre]),
        );
        timbresImportados.forEach(timbre =>
          timbresPorCaminho.set(timbre.caminho, timbre),
        );
        return Array.from(timbresPorCaminho.values());
      });
    } catch (erro) {
      Alert.alert(
        'Erro ao importar timbres',
        erro instanceof Error ? erro.message : String(erro),
      );
    }
  };

  const selecionarTimbre = async (timbre: TimbreLocal) => {
    try {
      await carregarTimbre(timbre.caminho);
      setMenuAberto(null);
    } catch (erro) {
      Alert.alert(
        'Erro ao carregar timbre',
        erro instanceof Error ? erro.message : String(erro),
      );
    }
  };

  const tocarNotaDisponivel = (nota: number, velocidade: number) => {
    if (motorAudioDisponivel()) tocarNota(nota, velocidade);
  };

  const soltarNotaDisponivel = (nota: number) => {
    if (motorAudioDisponivel()) soltarNota(nota);
  };

  return (
    <View className="flex-1 w-full h-screen bg-black">
      <Cabecalho
        aoAbrirMenuEsquerdo={() => setMenuAberto('esquerdo')}
        aoAbrirMenuDireito={() => setMenuAberto('direito')}
      />
      <Faixa />
      {tecladoVirtualAberto && (
        <TecladoVirtual
          aoFechar={() => setTecladoVirtualAberto(false)}
          aoTocarNota={tocarNotaDisponivel}
          aoSoltarNota={soltarNotaDisponivel}
        />
      )}

      {menuAberto === 'direito' && (
        <MenuLateral
          aoFechar={() => setMenuAberto(null)}
          aoAbrirLoja={() => {
            setMenuAberto(null);
            setLojaAberta(true);
          }}
          aoImportarTimbres={importarTimbres}
          aoSelecionarTimbre={selecionarTimbre}
          timbresLocais={timbresLocais}
          motorDisponivel={motorAudioDisponivel()}
          tecladoVirtualAberto={tecladoVirtualAberto}
          aoAlternarTecladoVirtual={() => {
            setTecladoVirtualAberto(aberto => !aberto);
            setMenuAberto(null);
          }}
        />
      )}

      {menuAberto === 'esquerdo' && (
        <MenuLateralEsquerdo aoFechar={() => setMenuAberto(null)} />
      )}

      {lojaAberta && <LojaDeTimbre aoFechar={() => setLojaAberta(false)} />}
    </View>
  );
}
