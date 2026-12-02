import './global.css';
import React, { useState } from 'react';
import { View } from 'react-native';
import Cabecalho from './src/componentes/Header';
import Faixa from './src/componentes/Faixa';
import MenuLateral from './src/componentes/MenuLateral';
import MenuLateralEsquerdo from './src/componentes/MenuLateralEsquerdo';
import LojaDeTimbre from './src/loja-de-timble/page';

export default function App() {
  const [menuAberto, setMenuAberto] = useState<'esquerdo' | 'direito' | null>(null);
  const [lojaAberta, setLojaAberta] = useState(false);

  return (
    <View className="flex-1 w-full h-screen bg-black">
      <Cabecalho
        aoAbrirMenuEsquerdo={() => setMenuAberto('esquerdo')}
        aoAbrirMenuDireito={() => setMenuAberto('direito')}
      />
      <Faixa />

      {menuAberto === 'direito' && (
        <MenuLateral
          aoFechar={() => setMenuAberto(null)}
          aoAbrirLoja={() => {
            setMenuAberto(null);
            setLojaAberta(true);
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
