import { Pressable, Text, View } from 'react-native';

type PropriedadesMenuLateral = {
    aoFechar: () => void;
    aoAbrirLoja: () => void;
};

export default function MenuLateral({ aoFechar, aoAbrirLoja }: PropriedadesMenuLateral) {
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

                <View className="rounded-lg border border-gray-700 bg-gray-900 px-4 py-4">
                    <Text className="text-gray-400">Opção 2</Text>
                </View>
            </View>
        </View>
    );
}
