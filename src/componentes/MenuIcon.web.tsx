import { Menu } from 'lucide-react';

type MenuIconProps = {
    size?: number;
    color?: string;
};

export default function MenuIcon({ size = 24, color = '#ffffff' }: MenuIconProps) {
    return <Menu size={size} color={color} />;
}
