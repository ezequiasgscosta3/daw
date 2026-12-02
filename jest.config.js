module.exports = {
  preset: '@react-native/jest-preset',
  transformIgnorePatterns: [
    'node_modules/(?!((jest-)?react-native|@react-native(-community)?|nativewind|react-native-css-interop)/)',
  ],
  moduleNameMapper: {
    '\\.css$': '<rootDir>/jest.cssMock.js',
  },
};
