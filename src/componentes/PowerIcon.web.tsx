import { Power } from 'lucide-react';

type PowerIconProps = {
    size?: number;
    color?: string;
};

export default function PowerIcon({ size = 24, color = '#ffffff' }: PowerIconProps) {
    return <Power size={size} color={color} />;
}
