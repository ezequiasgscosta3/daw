import { Pressable, Text, View } from 'react-native';

const teclasBrancas = [
  { numero: 48, nome: 'Dó' },
  { numero: 50, nome: 'Ré' },
  { numero: 52, nome: 'Mi' },
  { numero: 53, nome: 'Fá' },
  { numero: 55, nome: 'Sol' },
  { numero: 57, nome: 'Lá' },
  { numero: 59, nome: 'Si' },
  { numero: 60, nome: 'Dó' },
  { numero: 62, nome: 'Ré' },
  { numero: 64, nome: 'Mi' },
  { numero: 65, nome: 'Fá' },
  { numero: 67, nome: 'Sol' },
  { numero: 69, nome: 'Lá' },
  { numero: 71, nome: 'Si' },
  { numero: 72, nome: 'Dó' },
] as const;

const teclasPretas = [
  { numero: 49, nome: 'Dó sustenido', depoisDaTecla: 0 },
  { numero: 51, nome: 'Ré sustenido', depoisDaTecla: 1 },
  { numero: 54, nome: 'Fá sustenido', depoisDaTecla: 3 },
  { numero: 56, nome: 'Sol sustenido', depoisDaTecla: 4 },
  { numero: 58, nome: 'Lá sustenido', depoisDaTecla: 5 },
  { numero: 61, nome: 'Dó sustenido', depoisDaTecla: 7 },
  { numero: 63, nome: 'Ré sustenido', depoisDaTecla: 8 },
  { numero: 66, nome: 'Fá sustenido', depoisDaTecla: 10 },
  { numero: 68, nome: 'Sol sustenido', depoisDaTecla: 11 },
  { numero: 70, nome: 'Lá sustenido', depoisDaTecla: 12 },
] as const;

type PropriedadesTecladoVirtual = {
  aoFechar: () => void;
  aoTocarNota: (nota: number, velocidade: number) => void;
  aoSoltarNota: (nota: number) => void;
};

export default function TecladoVirtual({
  aoFechar,
  aoTocarNota,
  aoSoltarNota,
}: PropriedadesTecladoVirtual) {
  return (
    <View className="absolute bottom-0 left-0 right-0 z-30 h-[30%] border-t border-gray-700 bg-gray-950 px-2 py-1">
      <View className="mb-1 flex-row items-center justify-between">
        <Text className="text-xs text-gray-400">Teclado virtual</Text>
        <Pressable
          accessibilityRole="button"
          accessibilityLabel="Fechar teclado virtual"
          className="rounded bg-gray-800 px-2 py-1"
          onPress={aoFechar}
        >
          <Text className="text-xs text-white">Fechar</Text>
        </Pressable>
      </View>
      <View className="relative flex-1 flex-row">
        {teclasBrancas.map(tecla => (
          <Pressable
            key={tecla.numero}
            accessibilityRole="button"
            accessibilityLabel={`Tocar nota ${tecla.nome}`}
            className="flex-1 items-center justify-end border border-gray-500 bg-gray-100 pb-1"
            onPressIn={() => aoTocarNota(tecla.numero, 100)}
            onPressOut={() => aoSoltarNota(tecla.numero)}
          >
            <Text className="text-[9px] text-gray-700">{tecla.nome}</Text>
          </Pressable>
        ))}

        {teclasPretas.map(tecla => (
          <Pressable
            key={tecla.numero}
            accessibilityRole="button"
            accessibilityLabel={`Tocar nota ${tecla.nome}`}
            className="absolute top-0 z-10 h-[62%] w-[4.3%] rounded-b-md border border-gray-600 bg-gray-950"
            style={{
              left: `${((tecla.depoisDaTecla + 1) / teclasBrancas.length) * 100}%`,
              transform: [{ translateX: -8 }],
            }}
            onPressIn={() => aoTocarNota(tecla.numero, 100)}
            onPressOut={() => aoSoltarNota(tecla.numero)}
          />
        ))}
      </View>
    </View>
  );
}
