import { useState } from 'react';
import { Pressable, ScrollView, Text, View } from 'react-native';
import IconeReproducao from '../componentes/PlayIcon';

const categorias = [
  { id: 'piano', rotulo: 'Piano' },
  { id: 'camada', rotulo: 'Pad' },
  { id: 'cordas', rotulo: 'Cordas' },
  { id: 'sintetizador', rotulo: 'Synths' },
] as const;
type Categoria = (typeof categorias)[number]['id'];

const timbres = [
  {
    nome: 'Black Piano',
    categoria: 'piano',
  },
  {
    nome: 'E Piano',
    categoria: 'piano',
  },
  {
    nome: 'Grand Piano',
    categoria: 'piano',
  },
  {
    nome: 'Warm Pad',
    categoria: 'camada',
  },
  {
    nome: 'Cinematic Strings',
    categoria: 'cordas',
  },
  {
    nome: 'Lead Synth',
    categoria: 'sintetizador',
  },
] satisfies { nome: string; categoria: Categoria }[];

type PropriedadesLojaDeTimbre = {
  aoFechar: () => void;
};

export default function LojaDeTimbre({ aoFechar }: PropriedadesLojaDeTimbre) {
  const [categoriaSelecionada, setCategoriaSelecionada] =
    useState<Categoria>('piano');
  const [timbreEmReproducao, setTimbreEmReproducao] = useState<string | null>(
    null,
  );
  const timbresVisiveis = timbres.filter(
    timbre => timbre.categoria === categoriaSelecionada,
  );

  return (
    <View className="absolute inset-0 z-50 bg-black">
      <View className="flex-row items-center justify-between border-b border-gray-700 bg-gray-950 px-4 py-2">
        <View>
          <Text className="text-base font-bold text-white">
            Loja de timbres
          </Text>
          <Text className="text-xs text-gray-400">
            Explore sons para suas faixas
          </Text>
        </View>
        <Pressable
          accessibilityRole="button"
          accessibilityLabel="Fechar loja"
          className="rounded-lg bg-gray-800 px-3 py-1.5"
          onPress={aoFechar}
        >
          <Text className="text-sm font-medium text-white">Fechar</Text>
        </Pressable>
      </View>

      <ScrollView
        horizontal
        showsHorizontalScrollIndicator={false}
        className="max-h-[40px]"
        contentContainerClassName="items-center gap-2 px-4"
      >
        {categorias.map(categoria => {
          const selecionada = categoria.id === categoriaSelecionada;
          return (
            <Pressable
              key={categoria.id}
              accessibilityRole="button"
              accessibilityState={{ selected: selecionada }}
              className={`rounded-sm px-4 ${
                selecionada ? 'bg-blue-600' : 'bg-gray-800'
              }`}
              onPress={() => setCategoriaSelecionada(categoria.id)}
            >
              <Text
                className={`text-sm font-medium ${
                  selecionada ? 'text-white' : 'text-gray-300'
                }`}
              >
                {categoria.rotulo}
              </Text>
            </Pressable>
          );
        })}
      </ScrollView>

      <ScrollView
        className="flex-1"
        contentContainerClassName="flex-row flex-wrap items-start gap-3 p-4"
        showsVerticalScrollIndicator={false}
      >
        {timbresVisiveis.map(timbre => {
          const estaReproduzindo = timbreEmReproducao === timbre.nome;
          return (
            <View
              key={timbre.nome}
              className="w-[160px] rounded-lg border border-gray-700 bg-gray-900 p-3"
            >
              <Text
                className="text-sm font-semibold text-white"
                numberOfLines={1}
              >
                {timbre.nome}
              </Text>
              <View className="mt-3 flex-row items-center justify-between">
                <Pressable
                  accessibilityRole="button"
                  accessibilityLabel={
                    estaReproduzindo
                      ? `Parar ${timbre.nome}`
                      : `Ouvir ${timbre.nome}`
                  }
                  className="flex-row items-center gap-1 rounded-md bg-gray-800 px-2 py-1"
                  onPress={() =>
                    setTimbreEmReproducao(
                      estaReproduzindo ? null : timbre.nome,
                    )
                  }
                >
                  <IconeReproducao
                    size={16}
                    color="#60a5fa"
                    playing={estaReproduzindo}
                  />
                  <Text className="text-xs font-medium text-white">
                    {estaReproduzindo ? 'Parar' : 'Ouvir'}
                  </Text>
                </Pressable>
                <Text className="text-xs text-gray-500">Em breve</Text>
              </View>
            </View>
          );
        })}
      </ScrollView>
    </View>
  );
}
