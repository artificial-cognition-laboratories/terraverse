type x = number
type y = number
type candles = any

type State = {
    ///
}

// sense snapshot [x1, x2]
type Input = {
    timeseries: {
        x: [candles],
        y: [candles],
    }
    cursor: number // x
}

// infer
type L0 = {
    uptrend: "up" | "down"
    indicators: {
        n1: [x, y],
        n2: [x, y],
        n3: [x, y],
    },
}

type L1 = {
   rate: {
      "5min": "2%",
      "10min": "1.7%"
   } 
}

// deliberation
type Deliberation = {
    async deleberate(worldModel: any): Output {
        // decides the output
    
        
    }
}

type Output = {
    action: "nothing" | "buy" | "sell",
    probability: number
}
