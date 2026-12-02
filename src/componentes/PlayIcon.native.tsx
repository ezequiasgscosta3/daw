import { Play, Square } from 'lucide-react-native';

type PlayIconProps = {
    size?: number;
    color?: string;
    playing?: boolean;
};

export default function PlayIcon({ size = 24, color = '#ffffff', playing = false }: PlayIconProps) {
    const Icon = playing ? Square : Play;
    return <Icon size={size} color={color} />;
}
