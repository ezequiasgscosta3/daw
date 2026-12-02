import { Pressable, Text, View } from 'react-native';

type PropriedadesMenuLateralEsquerdo = {
    aoFechar: () => void;
};

export default function MenuLateralEsquerdo({ aoFechar }: PropriedadesMenuLateralEsquerdo) {
    return (
        <View className="absolute inset-0 z-40 flex-row">
            <View className="h-full w-[80%] max-w-[320px] border-r border-gray-700 bg-gray-950 p-5">
                <View className="mb-8 flex-row items-center justify-between border-b border-gray-700 pb-4">
                    <Text className="text-lg font-semibold text-white">Menu esquerdo</Text>
                    <Pressable
                        accessibilityRole="button"
                        accessibilityLabel="Fechar menu esquerdo"
                        className="rounded-lg bg-gray-800 px-3 py-2"
                        onPress={aoFechar}
                    >
                        <Text className="text-sm text-white">Fechar</Text>
                    </Pressable>
                </View>

                <View className="rounded-lg border border-gray-700 bg-gray-900 px-4 py-4">
                    <Text className="text-gray-400">Opções em breve</Text>
                </View>
            </View>
            <Pressable
                accessibilityRole="button"
                accessibilityLabel="Fechar menu esquerdo"
                className="flex-1 bg-black/70"
                onPress={aoFechar}
            />
        </View>
    );
}
