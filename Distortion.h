#pragma once
#include <cmath>
#include <algorithm>

class Distortion {
public:
    Distortion() : mPrevOutput(0.0f) {}

    void SetDrive(float drive) {
        mGainValue = drive;
        // 最大ゲインを少し調整（約50倍）。これにプリ・ゲインを組み合わせます。
        mDrive = 1.0f + (drive * 0.5f);
    }

    float Process(float input) {
        // 1. プリ・フィルター (High Pass風)
        // 低域の歪みすぎ（ブーミー感）を抑え、タイトな音にします。
        float x = input - mPrevInput;
        mPrevInput = input;
        
        // 2. プリ・ゲイン
        x *= mDrive;

        // 3. ソフト・クリッピング (多段風計算)
        // tanhの前に少し非線形な圧縮を挟むことで、ファズ的な絶壁を回避します
        float saturated = x / (1.0f + std::abs(x)); // ソフトな潰れ
        saturated = std::tanh(saturated * 1.5f + 0.05f) - std::tanh(0.05f);

        // 4. ポスト・フィルター (Low Pass / 6dB per oct)
        // これが最も重要です。ジリジリした高域を削り、滑らかにします。
        // ノブを上げるほど、少しだけフィルターを深くして耳の痛さを抑えます。
        float lpfCoeff = 0.4f - (mGainValue * 0.002f); 
        float output = mPrevOutput + lpfCoeff * (saturated - mPrevOutput);
        mPrevOutput = output;

        // 5. メイクアップゲイン
        return output * (1.2f + (mGainValue * 0.008f));
    }

private:
    float mDrive = 1.0f;
    float mGainValue = 0.0f;
    float mPrevInput = 0.0f;
    float mPrevOutput = 0.0f;
};