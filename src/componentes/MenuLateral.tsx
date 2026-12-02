import { Pressable, ScrollView, Text, View } from 'react-native';
import type { TimbreLocal } from '../audio/MotorAudio';

type PropriedadesMenuLateral = {
    aoFechar: () => void;
    aoAbrirLoja: () => void;
    aoImportarTimbres: () => void;
    aoSelecionarTimbre: (timbre: TimbreLocal) => void;
    timbresLocais: TimbreLocal[];
    motorDisponivel: boolean;
    tecladoVirtualAberto: boolean;
    aoAlternarTecladoVirtual: () => void;
};

export default function MenuLateral({
    aoFechar,
    aoAbrirLoja,
    aoImportarTimbres,
    aoSelecionarTimbre,
    timbresLocais,
    motorDisponivel,
    tecladoVirtualAberto,
    aoAlternarTecladoVirtual,
}: PropriedadesMenuLateral) {
    return (
        <View className="absolute inset-0 z-40 flex-row">
            <Pressable
                accessibilityRole="button"
                accessibilityLabel="Fechar menu"
                className="absolute inset-0 bg-black/70"
                onPress={aoFechar}
            />
            <View className="ml-auto h-full w-[80%] max-w-[320px] border-l border-gray-700 bg-gray-950 p-5">
                <View className="mb-8 flex-row items-center justify-between border-b border-gray-700 pb-4">
                    <Text className="text-lg font-semibold text-white">Menu</Text>
                    <Pressable
                        accessibilityRole="button"
                        accessibilityLabel="Fechar menu"
                        className="rounded-lg bg-gray-800 px-3 py-2"
                        onPress={aoFechar}
                    >
                        <Text className="text-sm text-white">Fechar</Text>
                    </Pressable>
                </View>

                <Pressable
                    accessibilityRole="button"
                    className="mb-3 rounded-lg bg-blue-600 px-4 py-4"
                    onPress={aoAbrirLoja}
                >
                    <Text className="font-medium text-white">Loja de timbre</Text>
                </Pressable>

                <View className="rounded-lg border border-gray-700 bg-gray-900 p-4">
                    <Text className="mb-3 text-gray-400">Opção 2</Text>
                    <Pressable
                        accessibilityRole="button"
                        accessibilityState={{ disabled: !motorDisponivel }}
                        className="rounded-lg bg-blue-600 px-4 py-3"
                        disabled={!motorDisponivel}
                        onPress={aoImportarTimbres}
                    >
                        <Text className="text-center font-medium text-white">
                            Importar timbres
                        </Text>
                    </Pressable>
                    <Pressable
                        accessibilityRole="button"
                        className="mt-2 rounded-lg border border-gray-600 px-4 py-3"
                        onPress={aoAlternarTecladoVirtual}
                    >
                        <Text className="text-center font-medium text-white">
                            {tecladoVirtualAberto ? 'Fechar teclado virtual' : 'Abrir teclado virtual'}
                        </Text>
                    </Pressable>

                    <ScrollView className="mt-3 max-h-40">
                        {timbresLocais.map(timbre => (
                            <Pressable
                                key={timbre.caminho}
                                accessibilityRole="button"
                                className="mb-2 flex-row items-center justify-between rounded-md bg-gray-800 px-3 py-2"
                                onPress={() => aoSelecionarTimbre(timbre)}
                            >
                                <Text className="mr-2 flex-1 text-sm text-white">
                                    {timbre.nome}
                                </Text>
                                <Text className="text-xs uppercase text-gray-400">
                                    {timbre.formato}
                                </Text>
                            </Pressable>
                        ))}
                    </ScrollView>
                </View>
            </View>
        </View>
    );
}
