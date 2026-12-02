import { Pressable, Text, View } from 'react-native';
import IconeMenu from './MenuIcon';

type PropriedadesCabecalho = {
    aoAbrirMenuEsquerdo: () => void;
    aoAbrirMenuDireito: () => void;
};

export default function Cabecalho({ aoAbrirMenuEsquerdo, aoAbrirMenuDireito }: PropriedadesCabecalho) {
    return (
        <View className="w-full h-[10%] flex-row border-b border-gray-700 bg-gray-950">
            <View className="w-1/6 items-center justify-center">
                <Pressable
                    accessibilityRole="button"
                    accessibilityLabel="Abrir menu esquerdo"
                    className="w-11 h-11 items-center justify-center rounded-lg"
                    onPress={aoAbrirMenuEsquerdo}
                >
                    <IconeMenu size={24} color="#ffffff" />
                </Pressable>
            </View>

            <View className="w-4/6 items-center justify-center">
                <Text className="text-lg font-semibold text-white">gsStage</Text>
            </View>

            <View className="w-1/6 items-center justify-center">
                <Pressable
                    accessibilityRole="button"
                    accessibilityLabel="Abrir menu direito"
                    className="w-11 h-11 items-center justify-center rounded-lg"
                    onPress={aoAbrirMenuDireito}
                >
                    <IconeMenu size={24} color="#ffffff" />
                </Pressable>
            </View>
        </View>
    );
}