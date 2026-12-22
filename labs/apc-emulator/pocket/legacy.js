// Adapt the controller sizing on Android System WebViews before container queries.
if(!CSS.supports('height','1cqw') && apc.shadowRoot){
  const sheet=apc.shadowRoot.querySelector('style');
  sheet.textContent=sheet.textContent.split('@container')[0].replace(/cqw/g,'vw')+
  ` .cap{top:5%;left:18%;right:18%;bottom:auto;margin:auto}
    .pad .cap{top:10%;left:6%;right:6%;bottom:10%}
    .knob .cap{left:20%;right:20%}
    .legend{left:0;right:0}
    .key{margin:0 1px}
    @media(max-width:545px){
      .deck{font-size:8px;padding-top:4vw}
      .top{grid-template-columns:1fr}
      .matrix{grid-template:repeat(6,10vw)/repeat(8,1fr) 1.38fr}
      .right{grid-template-rows:14vw 13vw}
      .soft{font-size:7px;top:-3vw}
      .octave{left:auto;right:2%;bottom:3vw}
      .keybed{height:36vw}
    }`;
  $('#zoom').hidden=true;
}
